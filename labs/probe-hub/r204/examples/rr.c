#include "dummy.h"
uint32_t dummy_rr(void *state, const fw_clock *clock) {
  (void)clock;
  dummy_state *s = state;
  if (s->pending)
    --s->pending;
  return s->pending;
}
