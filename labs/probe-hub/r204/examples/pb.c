#include "dummy.h"
/* Fold the entire interval, then its ordered batch. No synthesis. */
uint32_t dummy_pb(void *state, const fw_block *v) {
  (void)state;
  uint32_t word = 2166136261u;
  for (uint32_t i = 0; i < FW_FRAMES; i++)
    word = (word ^ (uint32_t)(v->clock.first + i)) * 16777619u;
  for (uint32_t i = 0; i < v->count; i++) {
    fw_midi m = v->events[i];
    word = (word ^ ((uint32_t)m.status << 16 | (uint32_t)m.a << 8 | m.b)) *
           16777619u;
  }
  return word;
}
