// Compare the entire emitted score across separate original and Studio builds.
#ifdef SOLO
#include "session.hpp"
#else
#include "train.hpp"
#endif
#include <cassert>
#include <cstdio>

static void trace(void *, const mini::Output &o) {
  std::printf("%llu %lld %u %u %u %u %u %u %u\n", (unsigned long long)o.frame, (long long)o.position,
              o.track, unsigned(o.port), o.midi.status, o.midi.a, o.midi.b, o.midi.source, o.id);
}
int main(int argc, char **) {
  constexpr unsigned duration = 69000; // Two complete performances plus the next downbeat.
#ifdef SOLO
  (void)argc;
  train::Session show({});
  show.load(1, true);
  auto &seq = show.seq;
  seq.attach({nullptr, trace});
  for (unsigned ms = 0; ms < duration; ++ms)
    show.tick();
#else
  static_assert(mini::slots == 3 && mini::maxRows == 256 && mini::maxRequests == 8);
  mini::Sequencer seq({nullptr, trace});
  studio::Train show;
  if (argc > 2) {
    mini::demo::load(seq, 1);
    show.resume(seq);
  } else {
    show.start(seq);
  }
  assert(show.automatic() && show.section() == 0 && seq.rows() == 125);
  assert(seq.transport().playing && seq.transport().milliBpm == 112000);
  if (argc > 1)
    show.tick(seq, duration);
  else {
    unsigned seen = 0;
    for (unsigned ms = 0; ms < duration; ++ms) {
      show.tick(seq, 1);
      const auto beat = seq.transport().position;
      const unsigned bar = (beat / mini::bar) % 16;
      assert(show.section() == bar && seq.pending() <= 8);
      // Look inside the bar, after an exact frame-zero transition has been processed.
      if (beat % mini::bar < mini::step / 16) continue;
      seen |= 1u << bar;
      if (bar == 0 || bar == 1) assert(!seq.head(1).enabled && seq.head(4).enabled);
      if (bar == 2) assert(seq.head(1).enabled && seq.head(7).enabled);
      if (bar == 7 || bar == 15) assert(seq.head(0).slot == 2 && !seq.head(7).enabled);
      if (bar == 8 || bar == 9) assert(!seq.head(0).enabled && seq.head(4).slot == 0);
      if (bar == 10) assert(seq.head(0).enabled && seq.head(0).slot == 1);
    }
    assert(seen == 0xffff);
  }
  assert(!seq.stats().rejected && !seq.stats().overflow && seq.transport().frame == duration * 48u);
#endif
}
