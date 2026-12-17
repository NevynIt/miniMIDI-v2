#include "patchbay/engine.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace patchbay;
using Clock = std::chrono::steady_clock;
using Point = Clock::time_point;
static double micro(Point a, Point b) {
  return std::chrono::duration<double, std::micro>(b - a).count();
}
struct Measurements {
  const char *label;
  std::vector<double> data;
  void add(Point start, Point end) { data.push_back(micro(start, end)); }
  void print(double deadline = 1000) {
    std::sort(data.begin(), data.end());
    std::printf("%-13s p50 %8.3f p99 %8.3f max %9.3f us  misses %zu / %zu\n", label,
                data[data.size() / 2], data[data.size() * 99 / 100], data.back(),
                size_t(data.end() - std::lower_bound(data.begin(), data.end(), deadline)),
                data.size());
  }
};
static void scale(void *, Block &b, unsigned n, float g) {
  for (unsigned i = 0; i < n; ++i)
    b.pcm[i] *= g;
}
static void shift(void *, Block &m, unsigned, float delta) {
  for (unsigned i = 0; i < m.count; ++i)
    m.events[i].a += uint8_t(delta);
}
constexpr int count = 12000;
static void run(unsigned frames, unsigned burst) {
  Engine e;
  auto port = [&](Kind k, Side s) { return e.port(e.node(), s, k, "test"); };
  auto a = port(Kind::audio, Side::source), b = port(Kind::audio, Side::source);
  auto l = port(Kind::audio, Side::sink), r = port(Kind::audio, Side::sink);
  auto keys = port(Kind::midi, Side::source), synth = port(Kind::midi, Side::sink),
       rec = port(Kind::midi, Side::sink);
  auto &w = e.edit();
  w.set({a, l}, true);
  w.set({a, r}, true);
  w.set({b, r}, true);
  w.set({keys, synth}, true);
  w.set({keys, rec, true}, true);
  w.chains[a].add({Kind::audio, scale, nullptr, .75f});
  w.chains[r].add({Kind::audio, scale, nullptr, .5f});
  w.chains[keys].add({Kind::midi, shift, nullptr, 2});
  if (e.submit() != Error::ok)
    std::abort();
  Measurements direct{"direct"}, gather{"collect"}, run{"run"}, deliver{"read sinks"},
      total{"prepared"}, edits{"edit"}, idle{"idle"};
  Block first(Block::Audio{}), second(Block::Audio{}), left(Block::Audio{}), right(Block::Audio{}),
      notes, played;
  unsigned errors = 0;
  double worst = 0, checksum = 0;
  for (unsigned step = 0; step < count; ++step) {
    float input[maxFrames];
    for (unsigned i = 0; i < frames; ++i)
      input[i] = float(((step + i) % 64) - 32.f) / 32;
    auto event = [&](unsigned i) {
      return Event{uint8_t(i * frames / std::max(burst, 1u)), 0x90, uint8_t(36 + (step + i) % 24),
                   99};
    };
    auto t0 = Clock::now();
    std::copy_n(input, frames, first.pcm);
    std::copy_n(input, frames, second.pcm);
    notes.clear(Kind::midi, frames);
    for (unsigned j = 0; j < burst; ++j)
      notes.push(event(j));
    played = notes;
    shift(nullptr, played, frames, 2);
    scale(nullptr, first, frames, .75f);
    for (unsigned i = 0; i < frames; ++i) {
      left.pcm[i] = first.pcm[i];
      right.pcm[i] = first.pcm[i] + second.pcm[i];
    }
    scale(nullptr, right, frames, .5f);
    auto t1 = Clock::now();
    e.begin(frames);
    e.audio(a, input, 0);
    e.audio(b, input, 0);
    for (unsigned j = 0; j < burst; ++j)
      e.send(keys, event(j));
    auto t2 = Clock::now();
    e.run();
    auto t3 = Clock::now();
    for (unsigned i = 0; i < frames; ++i) {
      checksum += e.block(r).pcm[i] + e.block(l).pcm[i];
    }
    checksum += e.block(synth).count + e.block(rec).count;
    auto t4 = Clock::now();
    direct.add(t0, t1);
    gather.add(t1, t2);
    run.add(t2, t3);
    deliver.add(t3, t4);
    total.add(t1, t3);
    for (unsigned i = 0; i < frames; ++i)
      worst = std::max({worst, double(std::abs(e.block(l).pcm[i] - left.pcm[i])),
                        double(std::abs(e.block(r).pcm[i] - right.pcm[i]))});
    errors += e.block(synth).count != burst || e.block(rec).count != burst;
    for (unsigned i = 0; i < burst; ++i)
      for (Id p : {synth, rec}) {
        auto &ev = e.block(p).events[i];
        auto expected = (p == synth ? played : notes).events[i];
        errors += ev.a != expected.a || ev.b != expected.b || ev.status != expected.status ||
                  ev.offset != expected.offset || ev.origin != keys;
      }
  }
  std::printf("\n%u frames, %u MIDI events/tick | max sample error %g, event errors %u, "
              "copies/tick %u, merges/tick %u, checksum %.2f\n",
              frames, burst, worst, errors, e.stats().copies / count, e.stats().merged / count,
              checksum);
  if (worst || errors || e.stats().dropped)
    std::abort();
  for (unsigned i = 0; i < 2400; ++i) {
    auto t = Clock::now();
    e.edit().set({b, l}, bool(i % 2));
    if (e.submit() != Error::ok)
      std::abort();
    edits.add(t, Clock::now());
    e.begin(frames);
    e.run();
    t = Clock::now();
    e.begin(frames);
    e.run();
    idle.add(t, Clock::now());
  }
  const double deadline = frames * 1e6 / 48000;
  for (auto m : {&direct, &gather, &run, &deliver, &total, &edits, &idle})
    m->print(deadline);
}

// Isolate the headroom choice. Both kernels sum two mono inputs and
// apply a half-gain insert. Fixed-point keeps a wide intermediate.
template <class T> void numeric(const char *label, double divisor) {
  T a[64], b[64], sink[64];
  double worst = 0, checksum = 0;
  Measurements measurement{label};
  for (unsigned n = 0; n < 5000; n++) {
    for (unsigned i = 0; i < 64; i++) {
      a[i] = T((.75 - (n % 23) / 29.) * divisor);
      b[i] = T((.75 - (i % 19) / 27.) * divisor);
    }
    auto start = Clock::now();
    for (unsigned i = 0; i < 64; i++)
      sink[i] = T((a[i] + b[i]) / 2);
    measurement.add(start, Clock::now());
    for (unsigned i = 0; i < 64; i++) {
      double ref = (1.5 - (n % 23) / 29. - (i % 19) / 27.) * .5;
      worst = std::max(worst, std::abs(sink[i] / divisor - ref));
      checksum += sink[i] / divisor;
    }
  }
  std::printf("%s max abs error %.9g, checksum %.4f\n", label, worst, checksum);
  measurement.print();
}
int main() {
  std::printf("Engine %zu bytes, Block %zu, Wiring %zu. Times include clock probes.\n",
              sizeof(Engine), sizeof(Block), sizeof(Wiring));
  numeric<float>("float32", 1);
  numeric<int16_t>("Q15 wide sum", 32768);
  run(48, 1);
  run(48, 32);
  run(64, 32);
}
