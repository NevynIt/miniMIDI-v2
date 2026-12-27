#include "dummy.h"
uint32_t dummy_call(void *state, uint32_t x) {
  (void)state;
  return x ^ (x >> 16);
}
