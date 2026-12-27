#ifndef MM_DUMMY_H
#define MM_DUMMY_H
#include "fw.h"
typedef struct {
  uint32_t pending;
} dummy_state;
uint32_t dummy_pb(void *, const fw_block *);
uint32_t dummy_rr(void *, const fw_clock *);
uint32_t dummy_call(void *, uint32_t);
#endif
