#ifndef MM_ROOM265_H
#define MM_ROOM265_H
#include "delay.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { VERSION265 = 1, CELLS265 = 238 };
typedef struct {
  delay250 pre;
  mm_cell *lines;
  const int16_t *send[2];
  int16_t *out;
  uint16_t cursor[6];
  int16_t damp[4];
  uint16_t decay;
  uint8_t mute;
} room265;
bool prepare265(room265 *, mm_arena *);
uint32_t pb265(void *, const fw_block *);
#ifdef __cplusplus
}
#endif
#endif
