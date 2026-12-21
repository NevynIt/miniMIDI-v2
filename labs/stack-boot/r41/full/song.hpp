#pragma once
#include <stdint.h>
// Four short chords. Every key has one 8192-frame sample at 48 kHz.
inline uint32_t mix(const int16_t *bank, unsigned root) {
  uint32_t hash = 2166136261u;
  const unsigned steps[] = {0, 5, 7, 0};
  for (unsigned k : steps) {
    const int16_t *p = bank + (root - 21 + k) * 8192;
    for (int i = 0; i < 8192; i++) {
      int y =
          (int(p[i]) + p[i + 4 * 8192] + p[i + 7 * 8192] + p[i + 12 * 8192]) /
          4;
      hash = (hash ^ uint16_t(y)) * 16777619u;
    }
  }
  return hash;
}
