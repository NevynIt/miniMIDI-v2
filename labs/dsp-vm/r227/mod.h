#ifndef MM_MOD227_H
#define MM_MOD227_H
#include "memory.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { VERSION227 = 1, SINE227 = 0, PULSE227, ENV227, FOLLOW227, INPUT227 };
typedef struct {
  uint32_t step, width;
  int16_t depth, offset;
  uint16_t attack, release, slew, low, high;
  uint8_t source, hold, curve;
} config227;
typedef struct {
  uint32_t phase;
  int16_t level, last;
  uint8_t gate;
} state227;
typedef struct {
  config227 cfg;
  state227 state;
  const uint32_t *wave;
  const int16_t *input;
  int16_t *output;
} mod227;
void reset227(mod227 *, uint32_t phase);
int16_t curve227(int16_t);
int16_t slew227(int16_t from, int16_t to, uint16_t up, uint16_t down);
uint32_t pb227(void *, const fw_block *);
#ifdef __cplusplus
}
#endif
#endif
