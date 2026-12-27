#ifndef KEYS249_H
#define KEYS249_H
#include "rack.h"
#include "synth.h"
typedef struct {
  p229_tables tables;
  struct {
    uint32_t phase;
    uint16_t level;
    int16_t pole;
  } slot[R249_CAP];
  uint8_t colour, cutoff;
} keys249;
bool fm249(void *, const note249 *, int32_t *);
#endif
