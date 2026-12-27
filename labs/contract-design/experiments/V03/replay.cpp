#include "adapters.hpp"
using namespace chain;
static constexpr Event score[] = {
#include "events.inc"
};
static constexpr unsigned times[] = {
#include "times.inc"
};
static constexpr unsigned pitch[] = {
#include "pitch.inc"
};
static constexpr unsigned frames = 737280;
static std::int16_t samples[frames];
#ifndef __wasm__
#include <cassert>
#include <cstdio>
#endif
extern "C" std::int16_t *render(unsigned mask) {
  Job<Emit> seq;
  Job<Split> split;
  Job<Join> join;
  Job<Voice> keys, bass;
  if (seq.prepare({}) != Result::ok || split.prepare({}) != Result::ok ||
      join.prepare({}) != Result::ok ||
      keys.prepare({0, 0, pitch}) != Result::ok ||
      bass.prepare({1, 0, pitch}) != Result::ok)
    return nullptr;
  MidiWindow src{}, a{}, b{}, mix{};
  unsigned j = 0;
  for (unsigned f = 0; f < frames; f += 32) {
    unsigned start = j;
    while (j < sizeof times / sizeof *times && times[j] < f + 32)
      ++j;
    Block t = f / 32;
    Pcm x{}, y{};
    if (seq.pb(t, {{score + start, j - start}, src}) != Result::ok ||
        split.pb(t, {src, a, b}) != Result::ok ||
        join.pb(t, {a, b, mix}) != Result::ok ||
        keys.pb(t, {mix, x}) != Result::ok ||
        bass.pb(t, {mix, y}) != Result::ok)
      return nullptr;
#ifndef __wasm__
    if (mask == 3)
      for (unsigned i = 0; i < mix.size(); i++) {
        auto &e = mix[i];
        std::printf("%u,%u,%u,%u,%u,%u\n", f + e.offset, start + i + 1,
                    unsigned(e.port), unsigned(e.message.status),
                    unsigned(e.message.a), unsigned(e.message.b));
      }
#endif
    for (unsigned k = 0; k < 32; k++)
      samples[f + k] =
          ((mask & 1) ? x.sample[k] : 0) + ((mask & 2) ? y.sample[k] : 0);
  }
  keys.stop();
  bass.stop();
  join.stop();
  split.stop();
  seq.stop();
  return samples;
}
#ifndef __wasm__
// Independent extension: inspect the same events without materializing another
// window.
struct Probe : Local {
  static constexpr Work work{0, 0, 0, 1, 0, Entries::pb};
  struct Ports {
    const MidiWindow &in;
    const Event *expected;
  };
  Result process(Setup, Block, const Ports &p) noexcept {
    if (!p.in.size())
      return Result::invalid;
    if(p.expected != &p.in[p.in.size()-1]) return Result::invalid;
    return Result::ok;
  }
};
int main() {
  constexpr unsigned N = MidiWindow::capacity;
  static_assert(Join::work.maxEvents() == 2 * N);
  assert(admitted(N, 0) && admitted(26, 25) && !admitted(26, 26) &&
         !admitted(N, 1));
  Job<Emit> seq;
  Job<Split> split;
  Job<Join> join;
  Job<Voice> voice;
  Job<Probe> monitor;
  assert(seq.prepare({}) == Result::ok && split.prepare({}) == Result::ok &&
         join.prepare({}) == Result::ok);
  assert(voice.prepare({0, 16, pitch}) == Result::invalid &&
         voice.prepare({0, 0, pitch}) == Result::ok);
  MidiWindow w{}, a{}, b{}, z{};
  assert(monitor.prepare({}) == Result::ok &&
         monitor.pb(0, {z, nullptr}) == Result::invalid);
  Event rows[N]{};
  for (unsigned i = 0; i < N; i++)
    rows[i] = {{176, 1, Byte(i)}, Byte(i % 2), 0};
  rows[N - 5] = {{144, 60, 99}, 0, 1};
  rows[N - 4] = {{128, 60, 0}, 0, 7};
  rows[N - 3] = {{144, 60, 80}, 0, 7};
  rows[N - 2] = {{176, 64, 127}, 0, 12};
  rows[N - 1] = {{144, 60, 0}, 0, 30};
  assert(seq.pb(0, {{rows, N + 1}, w}) == Result::invalid);
  assert(seq.pb(0, {{rows, N}, w}) == Result::ok && w.room() == 0);
  assert(split.pb(0, {w, a, b}) == Result::ok &&
         join.pb(0, {a, b, z}) == Result::ok);
  for (unsigned i = 0; i < 46; i++)
    assert(z[i].message.b == (i % 23) * 2 + i / 23);
  assert(z[N - 1].message.release() &&
         z.append(0, {176, 64, 0}, 31) == Delivery::full);
  assert(monitor.pb(1, {z, &z[N-1]}) == Result::ok);
  Pcm pcm{};
  assert(voice.pb(0, {z, pcm}) == Result::ok && pcm.sample[7] == -3840 &&
         pcm.sample[31] != 0);
  assert(b.append(0, {176, 64, 0}, 31) == Delivery::ok);
  assert(z.merge(a, b) == Delivery::full && z.size() == N &&
         z[N - 1].message.release() && a.size() + b.size() == N + 1);
  assert(join.pb(1, {a, b, z}) == Result::invalid);
  discard(z); // no stale use, owner still owes pedal up
  MidiWindow recovery{};
  assert(recovery.append(0, {176, 64, 0}, 0) == Delivery::ok &&
         voice.pb(1, {recovery, pcm}) == Result::ok && pcm.sample[0] == 0);
  assert(z.append(0, {248, 0, 0}, 31) == Delivery::ok &&
         z.append(0, {128, 60, 0}, 30) == Delivery::unordered);
  assert(z.append(0, {144, 128, 0}, 31) == Delivery::invalid);
  rows[1].offset = 32;
  assert(seq.pb(1, {{rows, 2}, w}) == Result::fault);
  discard(w);
  assert(seq.pb(2, {{rows, 1}, w}) == Result::stopped);
  assert(seq.prepare({}) == Result::ok &&
         seq.pb(3, {{rows, 1}, w}) == Result::ok);
  std::fprintf(
      stderr,
      "window=%zu jobs emit/split/join/voice/probe=%zu/%zu/%zu/%zu/%zu\n",
      sizeof w, sizeof seq, sizeof split, sizeof join, sizeof voice,
      sizeof monitor);
  puts("frame,id,source,status,a,b");
  auto file = fopen("out/native", "wb");
  assert(file);
  for (unsigned m = 1; m <= 3; m++) {
    assert(render(m));
    assert(fwrite(samples, 2, frames, file) == frames);
  }
  fclose(file);
}
#endif
