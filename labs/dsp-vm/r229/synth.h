#ifndef MM_SYNTH229_H
#define MM_SYNTH229_H
#include "memory.h"
#include "numeric208.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { P229_VOICES = 6, P229_EVENTS = 4 };
typedef struct {
  uint32_t phase, step;
  uint16_t level, position;
  int16_t filter;
  uint8_t key, velocity, age, tail;
} p229_voice;
typedef struct {
  p229_voice voices[P229_VOICES];
  uint16_t pending[128];
  uint8_t colour, cutoff, pedal;
} p229_state;
typedef struct {
  const uint32_t *wave, *pitch;
} p229_tables;
typedef struct {
  p229_state state;
  p229_tables tables;
  int16_t *output; // caller supplies one exclusive R207 window
} p229;
extern const uint32_t p229_wave[256], p229_pitch[128];
void p229_init(p229 *, p229_tables);
void p229_panic(p229 *);
uint32_t p229_pb(void *, const fw_block *);
// Fixed16 kernels from R16 envelope, R159 FM2 and one-pole, R208 table ABI.
static inline int16_t p229_osc(uint32_t *phase, uint32_t step,
                               const uint32_t *wave, int16_t depth) {
  uint32_t p = *phase;
  *phase += step;
  int16_t mod = mm208_mul(mm208_lookup(wave, p * 2u), depth);
  return mm208_lookup(wave, p + ((uint32_t)mod << 16));
}
static inline uint16_t p229_env(uint16_t level, int held) {
  return held ? (level >= 2016 ? 2048 : level + 32) : (level ? level - 1 : 0);
}
static inline int16_t p229_pole(int16_t old, int16_t x, uint16_t amount) {
  int32_t n =
      ((int32_t)x - old) * (int32_t)(amount > 32767 ? 32767 : amount) + 16384;
  return (int16_t)(old + (n >= 0 ? n / 32768 : -1 - ((-1 - n) / 32768)));
}
#ifdef __cplusplus
}
#endif
#endif
