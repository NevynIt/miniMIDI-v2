#ifndef FM245_H
#define FM245_H
#include "synth.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { FM245_VERSION = 1, DUO245 = 0, CHAIN245, PAIRS245, CAP245 = 4 };
typedef struct {
  uint32_t phase, step;
  int16_t last;
  uint16_t amp, mod;
  uint8_t key, velocity, tail;
} voice245;
typedef struct {
  p229_tables tables;
  int16_t *out;
  voice245 voice[CAP245];
  uint8_t graph, depth, feedback;
} fm245;
// MIDI channels 1..4 directly address the four independent slots.
uint32_t pb245(void *, const fw_block *);
#ifdef __cplusplus
}
#endif
#endif
