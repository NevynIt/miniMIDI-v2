#ifndef DELAY250_H
#define DELAY250_H
#include "pcm.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { VERSION250 = 1, MAX_CELLS250 = 512, ECHO250 = 0, CHORUS250, FLANGE250 };
typedef struct {
  uint32_t base, step; // Q16 samples and Q32 cycles per sample
  uint16_t depth;      // whole samples
  uint8_t mode;
} taps250;
typedef struct {
  mm_cell *ring;
  const int16_t *input;
  int16_t *output;
  uint32_t cells, head, phase;
  taps250 taps, previous;
  int16_t feedback;
  uint16_t wet; // 0..32768
  uint8_t started;
} delay250;
bool bind250(delay250 *, mm_arena *, unsigned cells);
uint32_t pb250(void *, const fw_block *);
#ifdef __cplusplus
}
#endif
#endif
