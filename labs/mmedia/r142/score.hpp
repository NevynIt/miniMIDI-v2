#pragma once
#include <cstdint>
// Identical MIDI timestamps on both boards, 48 stereo frames per tick.
// Call tick before servicing pages and rendering this ms. End at 4000 ms.
namespace r142 {
enum class Pattern { chord, stagger, shared, splits };
constexpr unsigned durationMs = 4000;
constexpr uint8_t spread[] = {60, 72, 84, 55, 67, 79, 63, 77};
constexpr uint8_t edges[] = {60, 61, 66, 67, 72, 73, 78, 79, 84, 90};
template <class Stage>
void tick(Stage &s, unsigned ms, Pattern pattern, unsigned voices) {
  if (ms == 3880)
    s.panic();
  if (ms == 300)
    s.sustain(true);
  if (ms == (pattern == Pattern::splits ? 880u : 3210u))
    s.sustain(false);
  if (pattern == Pattern::splits) {
    for (unsigned i = 0; i < sizeof(edges); i++) {
      if (ms == 330 * i)
        s.note(edges[i], 48);
      if (ms == 330 * i + 285)
        s.off(edges[i]);
    }
    return;
  }
  for (unsigned i = 0; i < voices && i < 8; i++) {
    unsigned key = pattern == Pattern::shared ? 48 + i : spread[i];
    unsigned at = pattern == Pattern::stagger ? i * 73 : 0;
    if (ms == at)
      s.note(key, 32);
    if (ms == at + 2490)
      s.off(key);
  }
}
} // namespace r142
