#include "reference.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <vector>
namespace footprint {
extern size_t used, peak, calls, releases;
}
namespace {
using namespace ref;
Sample pcm[MaxFrames], other[MaxFrames], baseline[MaxFrames];
constexpr uint8_t solo[] = {
#include "solo.inc"
};
void memory() {
  using namespace footprint;
  std::ofstream f("results/heap.csv");
  f << "voices,hostPayload,hostLoadPeak,hostRenderAllocations\n";
  for (auto bytes : {solo, Duo, Eight}) {
    size_t before = used;
    peak = before;
    {
      RackKeys vm({bytes, sizeof Duo});
      size_t stable = used - before, load = peak - before;
      auto &instrument = vm.rack.instruments[0];
      size_t voices = instrument.voices.size();
      auto &p = vm.rack.parts[0].vm->program();
      assert(p.outputs == 1 && !p.inputs);
      assert(vm.rack.parts.capacity() == voices &&
             instrument.voices.capacity() == voices);
      assert(vm.rack.shared[3].size() == 48 &&
             instrument.held.capacity() == 48 &&
             instrument.pedals.capacity() == 32);
      assert(voices == 1 || voices == 2 || voices == 8);
      // Account for every live byte on the host. For Arm, substitute sizes.cpp
      // values.
      size_t voice = sizeof(dsp::VM) + sizeof(dsp::Voice) + sizeof(dsp::Part) +
                     64 * sizeof(Sample);
      size_t shared = sizeof(dsp::Program) + 16 + sizeof(dsp::Instrument) +
                      48 * sizeof(dsp::Held) + 32 * sizeof(int) +
                      48 * sizeof(Sample) + 4 * sizeof(dsp::Label) + 24 * 8 +
                      3 * 4 + 71;
      assert(stable == voice * voices + shared);
      size_t count = calls + releases;
      take(vm, Score(Steal), 32, pcm, [](bool) {});
      assert(count == calls + releases);
      f << voices << "," << stable << "," << load << ",0\n";
      if (voices == 2)
        std::printf(
            "Duo code=%zu labels=%zu literals=%zu host VM=%zu part=%zu\n",
            p.code.size(), p.labels.size(), p.literals.size(), sizeof(dsp::VM),
            sizeof(dsp::Part));
    }
    assert(used == before);
  }
  static_assert(sizeof(solo) == sizeof(Duo) && sizeof(Duo) == sizeof(Eight));
}
void controls() {
  Keys<Shared> keys{};
  int out[64]{};
  auto send = [&](Event e) { keys.render(out, {&e, 1}); };
  send({0, Event::On, 1, 1, 62, 90});
  send({0, Event::On, 2, 1, 62, 91});
  send({0, Event::On, 1, 2, 62, 92});
  send({0, Event::CC, 1, 1, 64, 127});
  send({0, Event::Off, 1, 1, 62, 0});
  send({0, Event::On, 2, 1, 62, 0});
  assert(keys.voices[0].sustained && keys.voices[1].stage == Voice::Tail &&
         keys.voices[2].stage == Voice::Rise);
  send({0, Event::Disconnect, 1, 2});
  assert(keys.active() == 2 && keys.held == 0);
  send({0, Event::CC, 1, 1, 64, 0});
  assert(keys.voices[0].stage == Voice::Tail && !keys.pedalCount);
  send({0, Event::Panic});
  assert(!keys.active() &&
         std::all_of(out, out + 64, [](int x) { return !x; }));
  for (int i = 0; i < 48; i++)
    send({0, Event::On, 1, 1, 60, 127});
  for (int i = 0; i < 40; i++)
    send({0, Event::Off, 1, 1, 60, 0});
  for (auto &v : keys.voices)
    assert(v.stage != Voice::Tail);
  send({0, Event::CC, 1, 1, 123, 0});
  for (auto &v : keys.voices)
    assert(v.stage == Voice::Tail);
  send({0, Event::CC, 1, 1, 120, 0});
  assert(!keys.active() && !keys.held);
  for (int key = 0; key < 128; key++) {
    auto inc = dsp::increment(440 * std::exp2((key - 69) / 12.), 48000);
    assert(pitch(key) == inc);
  }
  for (int path : {DuoVM, Shared8, Compact8})
    run(path, [&](auto synth) {
      auto one = [&](Event e) { synth.render({out, 1}, {&e, 1}); };
      one({0, Event::On, 1, 1, 69, 127});
      for (int i = 1; i < 4321; i++)
        synth.render({out, 1}, {});
      one({0, Event::Off, 1, 1, 69});
      for (int i = 1; i < Release; i++) {
        assert(synth.active() == 1);
        synth.render({out, 1}, {});
      }
      assert(!synth.active() && !*out);
    });
}
void fidelity() {
  std::ofstream f("results/wave.csv");
  f << "path,rmsQ15,peakQ15\n";
  for (int w = 0; w < 3; ++w) {
    double sum = 0, worst = 0;
    constexpr int n = 1 << 20;
    for (int i = 0; i < n; ++i) {
      auto p = Phase(i) << 12;
      assert(wave<Compact>(p) == wave<Shared>(p));
      double y = w == 0   ? wave<Next>(p)
                 : w == 1 ? wave<Compact>(p) / 0.9
                          : wave<Shared>(p) / 0.9;
      double d = y - 32768 * std::sin(6.283185307179586 * i / n);
      sum += d * d;
      worst = std::max(worst, std::abs(d));
    }
    f << paths[Next8 + w] << "," << std::sqrt(sum / n) << "," << worst << "\n";
  }
}
void compare(bool timed) {
  using Clock = std::chrono::steady_clock;
  std::ofstream f("results/render.csv"), events("results/events.csv"), timing;
  f << "path,score,frames,voices,first,last,peakBeforeClip,clipped,hash\n";
  events << "score,frame,source,channel,event,a,b\n";
  if (timed) {
    timing.open("results/host.csv");
    timing << "path,score,block,blocks,medianNs,p99Ns,maxNs\n";
  }
  for (int scene = 0; scene < Count; scene++) {
    Score score(scene);
    for (unsigned i = 0; i < score.n; i++) {
      auto e = score.events[i];
      events << names[scene] << "," << e.frame << "," << e.source << ","
             << e.channel << ","
             << (e.type == Event::On    ? "on"
                 : e.type == Event::Off ? "off"
                                        : "cc")
             << "," << e.a << "," << e.b << "\n";
    }
    for (int path = 0; path < Paths; path++) {
      Result r;
      auto render = [&](int count, Sample *dst) {
        run(path, [&](auto synth) {
          auto calls = footprint::calls;
          r = take(synth, score, count, dst, [](bool) {});
          assert(calls == footprint::calls);
        });
      };
      render(32, pcm);
      assert(r.peak > 0 && r.last > score.release &&
             r.last < score.release + Release);
      if (path != Raw8)
        assert(!r.clipped);
      if (path == Raw8 && scene == Unison)
        assert(r.clipped);
      f << paths[path] << "," << names[scene] << "," << score.length << ","
        << r.voices << "," << r.first << "," << r.last << "," << r.peak << ","
        << r.clipped << "," << std::hex << r.hash << std::dec << "\n";
      for (int width : {17, 48, 64}) {
        render(width, other);
        assert(std::equal(pcm, pcm + score.length, other));
      }
      if (path == DuoVM || path == Quiet8 || path == Compact2 || path == Compact8)
        std::copy_n(pcm, score.length, baseline);
      if (path == Next2 || path == Next8 || path == Shared2 || path == Shared8) {
        auto i = std::mismatch(pcm, pcm + score.length, baseline).first - pcm;
        if (i != score.length) {
          std::fprintf(stderr, "%s %s sample %td = %d, expected %d\n",
                       paths[path], names[scene], i, pcm[i], baseline[i]);
          std::abort();
        }
      }
      if (path == Shared8 || path == DuoVM) {
        std::ofstream raw(std::string(paths[path]) + "-" + names[scene] +
                              ".s16le",
                          std::ios::binary);
        raw.write((char *)pcm, sizeof(Sample) * score.length);
      }
      if (!timed || !(scene == Note || scene == Chord || scene == Pedal))
        continue;
      for (int width : {32, 64}) {
        std::vector<int> ns;
        ns.reserve(10 * score.length / width + 10);
        Clock::time_point start;
        for (int repeat = 0; repeat < 9; repeat++)
          run(path, [&](auto synth) {
            auto measured = take(synth, score, width, other, [&](bool begin) {
              if (begin)
                start = Clock::now();
              else
                ns.push_back(
                    std::chrono::duration_cast<std::chrono::nanoseconds>(
                        Clock::now() - start)
                        .count());
            });
            assert(measured.hash == r.hash);
          });
        std::sort(ns.begin(), ns.end());
        timing << paths[path] << "," << names[scene] << "," << width << ","
               << ns.size() << "," << ns[ns.size() / 2] << ","
               << ns[ns.size() * 99 / 100] << "," << ns.back() << "\n";
      }
    }
  }
}
} // namespace
int main(int argc, char **) {
  controls();
  memory();
  fidelity();
  compare(argc == 1);
  std::puts("Seven scores, nine paths, four widths, MIDI ownership, heap and "
            "exact envelope passed");
}
