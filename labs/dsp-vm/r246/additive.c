#include "additive.h"
_Static_assert(FW_FRAMES == 32 && MM208_VERSION == 1 && P229_EVENTS == 4,
               "ABI");
// Triangular peaks in phase-step space. 2^25 = 375 Hz at 48 kHz.
static unsigned peak(uint32_t x, uint32_t centre) {
  unsigned d = (x > centre ? x - centre : centre - x) >> 12;
  return d >= 8192 ? 0 : 8192 - d;
}
static void shape(voice246 *v, unsigned profile, unsigned limit) {
  uint32_t h = 0;
  v->count = 0;
  for (unsigned j = 0; j < limit; j++) {
    if (v->step >= 0x80000000u - h)
      break;
    h += v->step;
    unsigned gain = 8192u >> j;
    if (profile) {
      unsigned first = profile == OPEN246 ? 2 : 1,
               second = profile == OPEN246 ? 5 : 3;
      gain = (j ? 256 : 3072) + peak(h, first << 25) +
             (peak(h, second << 25) >> 1);
    }
    v->gain[j] = gain;
    v->count++;
  }
}
uint32_t pb246(void *ctx, const fw_block *b) {
  additive246 *f = ctx;
  if (!f || !b || !f->out || !f->tables.wave || !f->tables.pitch ||
      f->profile > 2 || !f->partials || f->partials > 8 ||
      b->clock.rate != 48000 || b->clock.frames != 32 || b->count > 4 ||
      (b->count && !b->events))
    return 0;
  for (unsigned i = 0; i < b->count; i++) {
    fw_midi m = b->events[i];
    unsigned k = m.status & 240;
    if ((m.status & 15) >= 4 || (k != 128 && k != 144) || m.a > 127 ||
        m.b > 127)
      return 0;
  }
  for (unsigned i = 0; i < b->count; i++) {
    fw_midi m = b->events[i];
    voice246 *v = f->voice + (m.status & 15);
    if ((m.status & 240) == 144 && m.b) {
      v->key = m.a;
      v->velocity = m.b;
      v->step = f->tables.pitch[m.a];
      v->tail = 0;
      v->phase = 0;
      v->amp = 0;
    } else if (v->key == m.a)
      v->tail = 1;
  }
  for (unsigned i = 0; i < 4; i++)
    if (f->voice[i].velocity)
      shape(f->voice + i, f->profile, f->partials);
  for (unsigned j = 0; j < 32; j++) {
    int32_t sum = 0;
    for (unsigned i = 0; i < 4; i++) {
      voice246 *v = f->voice + i;
      if (!v->velocity)
        continue;
      v->amp = p229_env(v->amp, !v->tail);
      if (!v->amp) {
        v->velocity = 0;
        continue;
      }
      int32_t y = 0;
      uint32_t phase = v->phase;
      for (unsigned k = 0; k < v->count; k++, phase += v->phase)
        y += mm208_mul(mm208_lookup(f->tables.wave, phase), v->gain[k]);
      v->phase += v->step;
      sum += mm208_mul(mm208_sat(y), (v->amp * v->velocity) >> 5);
    }
    f->out[j] = mm208_sat(sum);
  }
  return 32;
}
#if UINTPTR_MAX == UINT32_MAX
_Static_assert(sizeof(additive246) == 144, "Arm layout");
#endif
