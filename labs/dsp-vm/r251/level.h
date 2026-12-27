#ifndef MM_LEVEL251_H
#define MM_LEVEL251_H
#include "mod.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { VERSION251 = 1, TREM251 = 1, RING251, SHAPE251, DRIVE251, COMP251 };
typedef struct {
  const int16_t *input, *carrier;
  int16_t *output;
  uint16_t attack, release;
  int16_t reduction;
  uint8_t mode;
} level251;
uint32_t pb251(void *, const fw_block *);
#ifdef __cplusplus
}
#endif
#endif
