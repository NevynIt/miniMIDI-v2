#ifndef BANK247_H
#define BANK247_H
#include "pcm.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { ZONES247 = 8, VOICES247 = 6, EVENTS247 = 4 };
typedef struct {
  view230 pcm;
  uint32_t hz, begin, end;
  uint16_t bank;
  uint8_t program, drum, root, low, high, soft, hard;
} zone247;
typedef struct {
  zone247 zone;
  uint32_t step[49];
} prepared247;
typedef struct {
  uint32_t pos, frac, step;
  uint16_t rank, level;
  uint8_t zone, key, velocity, age, tail;
} voice247;
typedef struct {
  const prepared247 *zones;
  int16_t *out;
  voice247 voices[VOICES247];
  uint16_t pending[128];
  uint32_t misses, steals;
  uint16_t bank, select;
  uint8_t count, channel, program, pedal, ready;
} player247;
// Off audio thread. Publish only successful immutable results.
bool prepare247(prepared247 *, const zone247 *);
uint32_t pb247(void *, const fw_block *);
#ifdef __cplusplus
}
#endif
#endif
