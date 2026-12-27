#pragma once
#include "fw.h"
struct Voice213 {
  unsigned phase, level, gate;
  int32_t pcm[32];
};
extern "C" void init213(void *);
extern "C" void stop213(void *);
extern "C" uint32_t pulse213(void *, const fw_block *);
