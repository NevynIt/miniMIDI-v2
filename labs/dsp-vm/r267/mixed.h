#ifndef MM_MIX267_H
#define MM_MIX267_H
#include "memory.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { VERSION267 = 1 };
typedef struct {
  mm_cell input, output;
  uint16_t gain, peak;
  fw_midi meter;
  uint8_t velocity;
} mix267;
uint32_t mix_pb267(void *, const fw_block *);
uint32_t scale267(mix267 *, uint32_t);
#ifdef __cplusplus
}
#endif
#endif
