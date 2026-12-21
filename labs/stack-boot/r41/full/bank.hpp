#pragma once
#include "increments.h"
#include <stdint.h>
// Additive pluck. Integer phase increments and envelopes shared by A and host.
inline int triangle(uint32_t p) {
  int q = p >> 16;
  return (q < 32768 ? q : 65535 - q) * 2 - 32767;
}
inline void sampleBlock(unsigned block, uint8_t *dst) {
  uint32_t step = steps[block / 4];
  for (unsigned i = 0; i < 2048; i++) {
    unsigned frame = 2048 * (block % 4) + i;
    uint32_t p = step * frame;
    int tone = triangle(p) / 2 + triangle(p * 2) / 4 + triangle(p * 3) / 8;
    int env = frame < 64 ? frame * 128 : 8192 - frame;
    int v = tone * env / 8192;
    dst[i * 2] = v & 255;
    dst[i * 2 + 1] = (v >> 8) & 255;
  }
}
