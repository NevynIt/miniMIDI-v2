#ifndef MM246_H
#define MM246_H
#include "synth.h"
#ifdef __cplusplus
extern "C" {
#endif
enum {
  VERSION246 = 1,
  HARMONIC246 = 0,
  OPEN246 = 1,
  ROUND246 = 2,
  PARTIALS246 = 8,
  VOICES246 = 4
};
typedef struct {
  uint32_t phase, step;
  int16_t gain[8];
  uint16_t amp;
  uint8_t velocity, key, tail, count;
} voice246;
typedef struct {
  p229_tables tables;
  int16_t *out;
  voice246 voice[4];
  uint8_t profile, partials;
} additive246;
uint32_t pb246(void *, const fw_block *);
#ifdef __cplusplus
}
#endif
#endif
