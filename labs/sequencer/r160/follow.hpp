#pragma once
#include "mm160.hpp"

namespace mm160 {
// Optional R157 projection. Refuse an incompatible layout as a unit.
// Caller owns the track mapping, edits, launches and feedback schedule.
template <class State> bool publishHeads(const mini::Sequencer &s, State &ui) {
  Position positions[8];
  for (int i = 0; i < 8; i++) {
    auto &p = positions[i];
    p = position(s, i);
    if (p.slot < 0 || p.slot >= 5 || p.pending >= 5 || p.steps > 32) return false;
  }
  auto t = s.transport();
  ui.playing = t.playing;
  ui.paused = t.paused;
  ui.recording = t.recorder >= 0;
  for (unsigned i = 0; i < 8; i++) {
    const auto &p = positions[i];
    ui.song.slot[i] = uint8_t(p.slot);
    ui.song.stopped[i] = !p.enabled;
    ui.cursor[i].step = int(p.step);
    ui.cursor[i].secondHalf = p.tick % mini::step >= mini::step / 2;
    ui.cursor[i].pending = p.pending;
  }
  return true;
}
} // namespace mm160
