#include "deck.hpp"
#include <cstdio>
#include <new>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
#else
#include <chrono>
#define API extern "C"
#endif

namespace {
using namespace reel;
Media disks[3];
Deck deck(disks, true);

// Host-only observer. No frames from these arrays feed either the clock or
// the looper. Compare the mix at print time, on disk and after the wrap.
struct Turn {
  Frame audio[frames];
  unsigned crc() const { return ~tape::update(~0u, audio, sizeof audio); }
};
Turn reference[3], live, replay;
#ifndef __EMSCRIPTEN__
using Clock = std::chrono::steady_clock;
struct Cost {
  long long ns[blocks]{}, sum = 0;
  unsigned n = 0;
  void log(Clock::duration d) {
    assert(n < blocks);
    ns[n++] = std::chrono::duration_cast<std::chrono::nanoseconds>(d).count();
    sum += ns[n - 1];
  }
  void report(const char *label) {
    assert(n == blocks);
    std::sort(ns, ns + n);
    fprintf(stderr, "%s,%lld,%lld,%lld,%lld,%td\n", label, sum / n, ns[n / 2], ns[n * 99 / 100],
            ns[n - 1], ns + n - std::upper_bound(ns, ns + n, 1000000));
  }
};
#endif
struct Observer {
  unsigned target;
  int gain;
#ifndef __EMSCRIPTEN__
  Clock::time_point begin;
  Cost print, play;
  void start() {
    begin = Clock::now();
  }
  void end(bool printing) {
    (printing ? print : play).log(Clock::now() - begin);
  }
#else
  void start() {}
  void end(bool) {}
#endif
  void collect(unsigned i, bool printing, const Frame *dry, const r120::Stereo &mix) {
    if (!printing) assert(!deck.band.layer && !deck.band.clock.rows() && !deck.band.rack.index());
    for (unsigned j = 0; j < block; j++) {
      unsigned f = (i % blocks) * block + j;
      Frame sample{mix.pcm[2 * j], mix.pcm[2 * j + 1]};
      Frame &expected = reference[target - 1].audio[f];
      if (printing) {
        Frame old = target > 1 ? reference[target - 2].audio[f] : Frame{};
        live.audio[f] = dry[j];
        auto add = [&](int a, int b) {
          return int16_t(std::clamp(a + b * gain / 10000, -32768, 32767));
        };
        expected = {add(dry[j].l, old.l), add(dry[j].r, old.r)};
      } else {
        assert(dry[j] == Frame{});
        replay.audio[f] = sample;
      }
      assert(sample == expected);
    }
  }
};
char line[256];
#ifndef __EMSCRIPTEN__
bool timing = false;
#endif
} // namespace

API void resetReel(int split) {
  deck.~Deck();
  new (&deck) Deck(disks, split);
}
API void stopReel() {
  deck.stop();
}
API Frame *samples(int dry) {
  return dry ? live.audio : replay.audio;
}
API const char *runTurn(int command, int feedback, int fault) {
  assert(command >= -1 && command <= 1);
  const unsigned before = deck.kept, target = before + command;
  assert(target >= 1 && target <= 3);
  Observer watch{};
  watch.target = target;
  watch.gain = feedback;
  Config c{};
  switch (fault) {
  case 0:
    break;
  case 1:
    c.stall = longUs;
    break;
  case 2:
    c.stall = briefUs;
    break;
  case 3:
    c.late = true;
    break;
  case 4:
    c.corrupt = true;
    break;
  case 5:
    c.badSync = true;
    break;
  case 6:
    c.interrupt = true;
    break;
  case 7:
    c.ppm = driftPpm;
    break;
  case 8:
    c.ppm = -driftPpm;
    break;
  case 9:
    c.depth = 4;
    break;
  default:
    assert(false);
  }
  const bool ok = deck.cycle(command, feedback, c, watch);
  auto r = deck.result;
  auto s = r.io;
  assert(ok == (s.error == OK) && deck.kept == (ok ? target : before));
  assert(!deck.band.clock.rows() && !deck.band.clock.scheduled() && !deck.band.rack.index());
  if (ok) {
    assert(!r.seam && !r.clips && r.peak && !s.misses);
    auto &bank = deck.bank[target - 1];
    for (unsigned p = 0; p < pages; p++) {
      auto &stored = bank.media->file[p];
      assert(bank.valid(p, stored));
      assert(!memcmp(stored.audio.samples, replay.audio + p * tape::Frames, sizeof(tape::Audio)));
    }
#ifndef __EMSCRIPTEN__
    if (timing && command == 1) {
      watch.print.report("live");
      watch.play.report("tape");
    }
#endif
  } else
    assert(s.misses && !deck.band.clock.transport().playing);
  snprintf(line, sizeof line, "%u,%d,%d,%d,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%08x",
           deck.split ? 2u : 1u, command, feedback, fault, deck.kept, unsigned(s.error), s.first,
           s.misses, r.rows, r.attacks, r.voices, r.peak, r.clips, r.seam, s.reads, s.writes, s.low,
           s.high, s.drain, ok ? frames : 0, ok ? replay.crc() : 0);
  return line;
}

#ifndef __EMSCRIPTEN__
// Negative control. A worker that numbered packets from its own clock
// would accumulate a full block of skew during the first turn.
void independentClock(int ppm) {
  auto peer = LinkBuffer::peer(r120::Role::B);
  unsigned first = 0;
  for (unsigned ms = 1; ms <= 120000; ms++) {
    int slip = int(int64_t(ms) * ppm / 1000000);
    if (!slip || first) continue;
    auto k = ms + r120::Hop;
    r120::Wire wrong;
    wrong.begin(peer, k + slip);
    assert(wrong.put(r120::Main, r120::Stereo{}));
    wrong.seal();
    assert(r120::Input(&wrong, peer, k).result == r120::Result::Number);
    first = ms;
  }
  assert(first == 1667);
  fprintf(stderr, "free ppm=%d first_reject_ms=%u skew_at_120s_frames=%d\n", ppm, first,
          120 * 48 * ppm / 1000);
}
int main() {
  independentClock(-driftPpm);
  independentClock(driftPpm);
  fprintf(stderr,
          "bytes Deck=%zu Band=%zu Rack=%zu Rhythm=%zu Keys=%zu Bank=%zu Stream=%zu Link=%zu Page=%zu "
          "Media=%zu\n",
          sizeof(Deck), sizeof(Band), sizeof(Rack), sizeof(Rhythm), sizeof(Keys), sizeof(Bank),
          sizeof(Stream), sizeof(LinkBuffer), sizeof(Page), sizeof(Media));
  fprintf(stderr, "phase,mean_ns,p50_ns,p99_ns,max_ns,over_1ms\n");
  puts("boards,command,basis_points,fault,kept,error,at_ms,misses,rows,attacks,voices,peak,clips,seam,"
       "reads,writes,min_read,max_write,drain_us,frames,crc32");
  auto run = [](int cmd, int fault = 0, Failure want = OK, int gain = 10000) {
    puts(runTurn(cmd, gain, fault));
    assert(deck.result.io.error == want);
    return replay.crc();
  };
  resetReel(0);
#ifdef REEL_DEEP
  timing = true;
  run(1);
  auto duo = run(1);
  run(1);
  assert(run(-1) == duo);
  stopReel();
#else
  auto base = run(1);
  run(1, 0, Full);
  assert(run(0) == base);
  resetReel(1);
  timing = true;
  assert(run(1) == base);
  auto duo = run(1), trio = run(1);
  timing = false;
  assert(duo != base && trio != duo && run(0) == trio && run(-1) == duo);
  auto failed = [&](int fault, Failure why) {
    run(1, fault, why);
    assert(run(0) == duo);
  };
  failed(1, Full);
  failed(3, Link);
  failed(4, Invalid);
  failed(5, Sync);
  failed(6, Interrupted);
  failed(9, Full);
  for (int fault : {2, 7, 8, 0}) {
    assert(run(1, fault) == trio);
    assert(run(-1) == duo);
  }
  assert(run(1, 0, OK, 5000) != trio);
  stopReel();
  Frame quiet[block]{};
  deck.band.render(quiet);
  for (auto &x : quiet)
    assert(x == Frame{});
  assert(!deck.band.clock.transport().playing);
#endif
}
#endif
