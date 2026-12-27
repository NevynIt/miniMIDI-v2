#ifndef MM249_H
#define MM249_H
#include "memory.h"
enum { R249_VERSION = 1, R249_CAP = 6, R249_EVENTS = 4 };
typedef struct {
  uint16_t position;
  uint8_t slot, layer, key, velocity, fresh, tail;
} note249;
// Reset slot on fresh. Add 32 Q15 samples into sum. False retires slot.
typedef bool (*voice249)(void *, const note249 *, int32_t *sum);
typedef struct {
  voice249 run;
  void *state;
} layer249;
typedef struct {
  layer249 layers[2];
  note249 notes[R249_CAP]; // oldest first
  uint16_t pending[128];
  uint32_t steals;
  uint8_t used, mask, pedal;
} rack249;
// Zero-initialize before binding. Bindings live until rack reset.
bool activate249(rack249 *, unsigned mask);
uint32_t play249(rack249 *, const fw_block *, int16_t *out);
typedef struct {
  rack249 rack;
  int16_t *output;
} pb249_state;
uint32_t pb249(void *, const fw_block *);
#endif
