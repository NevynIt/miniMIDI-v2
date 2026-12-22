#pragma once
#include "mini/sequencer.hpp"
#include "tape.hpp"

namespace mm160 {
// Snapshot the cursor for the next frame. Never dispatch a MIDI event,
// change a selection, activate a pending request, or advance the clock.
struct Position {
  uint64_t frame;
  bool playing;
  unsigned step, steps, beat;
  int slot;
  mini::Tick tick;
  uint32_t lap;
  bool enabled;
  int pending;

  unsigned window(unsigned width, unsigned manualFirst) const {
    if (!width || !steps) return manualFirst;
    if (width >= steps) return 0;
    if (!playing) return manualFirst;
    return step / width * width;
  }
};

inline Position position(const mini::Sequencer &song, int track = 0) {
  const auto t = song.transport();
  auto h = song.head(track);
  if (h.slot < 0) return {t.frame, false, 0, 0, 0, mini::none, 0, 0, false, mini::none};
  auto pattern = song.pattern({track, h.slot});
  // advance() is half-open. At the endpoint the core hasn't dispatched
  // the next lap yet. Normalize just the visible phase here.
  if (h.enabled && h.position >= pattern.length) {
    h.position -= pattern.length;
    if (h.count) {
      h.slot = h.chain[(h.index + 1) % h.count];
      pattern = song.pattern({track, h.slot});
      h.lap = 0;
    } else if (pattern.loop)
      ++h.lap;
    else {
      h.enabled = false;
      h.position = pattern.length - 1;
    }
  }
  if (h.position >= pattern.length) h.position = pattern.length - 1;
  unsigned index = unsigned(h.position / mini::step);
  unsigned steps = unsigned((pattern.length + mini::step - 1) / mini::step);
  auto direction = song.mix(track).direction;
  if (direction == mini::Direction::Reverse || (direction == mini::Direction::Pendulum && (h.lap & 1)))
    index = steps - 1 - index;
  return {
      t.frame,  t.playing && h.enabled, index, steps, index / 4, h.slot, h.position, h.lap, h.enabled,
      h.pending};
}
} // namespace mm160
