#pragma once
#include "hat.hpp"
#include "mm160.hpp"

namespace hat {
// Optional projection for one 1..32 step track. Larger clips are left intact.
// Recompute the hit mask at a project/clip edit, not for every display row.
inline bool follow(State &s, const mini::Sequencer &song, int lane) {
  if (lane < 0 || lane >= mini::tracks)
    return false;
  auto h = mm160::position(song, lane);
  s.running = h.playing;
  if (h.slot < 0 || !h.steps || h.steps > 32 || h.step >= h.steps) {
    s.steps = 0;
    return false;
  }
  s.steps = Byte(h.steps);
  s.step = Byte(h.step);
  s.clip = Byte(h.slot);
  s.lane = Byte(lane);
  return true;
}
inline uint32_t hits(const State &s, const mini::Sequencer &song) {
  uint32_t mask = 0;
  for (int i = 0; i < song.rows(); i++) {
    mini::Row r;
    if (!song.row(i, r) || r.target.track != s.lane ||
        r.target.slot != s.clip || !r.event.midi.on())
      continue;
    auto step = r.event.at / mini::step;
    if (step >= 0 && step < 32)
      mask |= 1u << step;
  }
  return mask;
}
} // namespace hat
