#ifndef MM_CV233_H
#define MM_CV233_H
#include "control.h"
#include "memory.h"
#include "mm_comm.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { VERSION233 = 1, PITCH233 = 0, GATE233, TRIG233, CLOCK233 };
typedef struct {
  mm_cell lane[4];
  const mc_window *in;
  const uint8_t *offset;
  int16_t pitch;
  uint8_t zero, note, gate, trig, clock;
} cv233;
uint32_t pb233(void *, const fw_block *);
typedef struct {
  uint8_t zero, pitch, held, active;
} reverse233;
int back233(reverse233 *, const hc_event *, mc_window *,
            uint8_t offsets[MC_EVENTS]);
uint16_t dac233(int16_t pitch, uint16_t lo, uint16_t hi);
#ifdef __cplusplus
}
#endif
#endif
