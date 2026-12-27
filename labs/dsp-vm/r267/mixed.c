#include "mixed.h"
_Static_assert(sizeof(mix267) == 136 && MM_MEMORY_VERSION == 1 &&
                   FW_VERSION == 1 && FW_FRAMES == 32,
               "ABI");
uint32_t mix_pb267(void *ctx, const fw_block *b) {
  mix267 *m = ctx;
  if (!m || !b || b->clock.rate != 48000 || b->clock.frames != 32 ||
      b->count > 1 || m->gain > 256 || m->velocity > 127)
    return 0;
  if (b->count) {
    const fw_midi *e = b->events;
    if (!e || e->a > 127 || e->b > 127)
      return 0;
    if (e->status == 144)
      m->velocity = e->b;
    if (e->status == 128)
      m->velocity = 0;
  }
  unsigned peak = scale267(m, m->gain * m->velocity);
  m->peak = peak;
  m->meter.status = 176;
  m->meter.a = 74;
  m->meter.b = peak >> 8;
  return 32;
}
