#pragma once
#include "../r04/project.hpp"
#include "mini/performance.hpp"
#include "score.hpp"
#include <cstring>

namespace night {
using namespace mini;
inline size_t bytes;
inline bool read(void *out, unsigned n) {
  if (bytes + n > sizeof(night8)) return false;
  std::memcpy(out, night8 + bytes, n);
  bytes += n;
  return true;
}
constexpr unsigned target = 3; // empty slot beside the three R46 tracks
constexpr Ports musical = 7;   // PC, APC keys, Aux. Panel is separate.
using Deck = Performance<512>;

inline bool load(Sequencer &s, CueTrack &c) {
  bytes = 0;
  if (!score::load(s, c, read) || bytes != sizeof(night8) || s.transport().playing) return false;
  // Scene 2 leaves the band running and drops just Halo at the next bar.
  Scene breakScene;
  for (auto &slot : breakScene.slots)
    slot = keep;
  breakScene.slots[1] = 1;
  return s.scene(1, breakScene) && s.pattern({target, 0}, {8 * bar, true});
}
} // namespace night
