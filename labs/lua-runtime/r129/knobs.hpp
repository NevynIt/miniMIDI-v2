#pragma once
#include "gesture.hpp"
#include "panel.hpp"

namespace r129 {
// R107, 120 BPM. Run on the musical owner only, before each 48-frame block.
// The adapter borrows the sequencer clock and two existing Reed fields.
struct Knobs {
  Motion motion;
  bool begin(live::Panel &p) {
    auto t = p.m.seq.transport();
    if (p.m.panic || !t.playing || t.milliBpm != 120000) {
      motion.stop();
      return false;
    }
    if (t.position % mini::step) return false;
    return motion.edge(Id(t.position / mini::step));
  }
  Byte apply(live::Panel &p) {
    auto &s = p.m.song.strip[2];
    return motion.apply(s.tone, s.x);
  }
  // Wrap a single already-admitted relative APC event. Never re-send it.
  // Non-target controls and normal playing continue through the usual path.
  template <class Submit> bool turn(live::Panel &p, Id source, int cc, int delta, Submit submit) {
    if (p.m.panic || !source || delta < -64 || delta > 63) return false;
    if ((cc != 48 && cc != 53) || p.bank != 3 || p.t != 2 || !delta) {
      submit();
      return false;
    }
    auto &s = p.m.song.strip[2];
    const Lane lane = cc == 48 ? Tone : Send;
    const Byte &field = lane == Tone ? s.tone : s.x;
    const Byte before = field;
    submit();
    if (motion.writing(source)) return motion.observed(source, lane, before, field);
    motion.take(lane);
    return before != field;
  }
};
} // namespace r129
