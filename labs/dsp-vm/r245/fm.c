#include "fm.h"
_Static_assert(MM208_VERSION == 1 && FW_FRAMES == 32 && P229_EVENTS == 4,
               "ABI");
// Atlas integer ratios. Locked harmonic phases share one wrapping accumulator.
static int16_t op(const uint32_t *wave, uint32_t phase, int16_t in,
                  int16_t amount) {
  return mm208_lookup(wave, phase + ((uint32_t)mm208_mul(in, amount) << 16));
}
static int16_t tick(fm245 *f, voice245 *v) {
  const uint32_t *w = f->tables.wave;
  uint32_t p = v->phase;
  v->phase += v->step;
  v->mod = p229_env(v->mod, !v->tail);
  // Modulator attack is twice as fast as the carrier.
  if (!v->tail)
    v->mod = p229_env(v->mod, 1);
  int16_t depth = (v->mod * f->depth) >> 4;
  int16_t m =
      op(w, p * (f->graph == DUO245 ? 2u : 7u), v->last, f->feedback * 96);
  v->last = m;
  if (f->graph == DUO245)
    return op(w, p, m, depth);
  int16_t a = op(w, p * 4, m, depth);
  if (f->graph == CHAIN245) {
    a = op(w, p * 5, a, depth);
    a = op(w, p * 3, a, depth);
    a = op(w, p * 2, a, depth);
    return op(w, p, a, depth);
  }
  int16_t b = op(w, p * 3, mm208_lookup(w, p * 5), depth);
  int16_t c = op(w, p, mm208_lookup(w, p * 2), depth);
  return (a + b + c * 2) / 4;
}
uint32_t pb245(void *ctx, const fw_block *b) {
  fm245 *f = ctx;
  if (!f || !b || !f->out || !f->tables.wave || !f->tables.pitch ||
      f->graph > PAIRS245 || f->depth > 127 || f->feedback > 127 ||
      b->clock.rate != 48000 || b->clock.frames != 32 || b->count > 4 ||
      (b->count && !b->events))
    return 0;
  for (unsigned i = 0; i < b->count; i++) {
    fw_midi m = b->events[i];
    unsigned k = m.status & 240;
    if ((m.status & 15) >= CAP245 || (k != 128 && k != 144) || m.a > 127 ||
        m.b > 127)
      return 0;
  }
  for (unsigned i = 0; i < b->count; i++) {
    fw_midi m = b->events[i];
    voice245 *v = f->voice + (m.status & 15);
    if ((m.status & 240) == 144 && m.b) {
      v->key = m.a;
      v->velocity = m.b;
      v->step = f->tables.pitch[m.a];
      v->tail = 0;
      v->phase = 0;
      v->amp = v->mod = 0;
      v->last = 0;
    } else if (v->key == m.a)
      v->tail = 1;
  }
  for (unsigned j = 0; j < 32; j++) {
    int32_t sum = 0;
    for (unsigned i = 0; i < CAP245; i++) {
      voice245 *v = f->voice + i;
      if (!v->velocity)
        continue;
      v->amp = p229_env(v->amp, !v->tail);
      if (!v->amp) {
        v->velocity = 0;
        v->mod = 0;
        continue;
      }
      int16_t x = tick(f, v);
      sum += mm208_mul(x, (v->amp * v->velocity) >> 5);
    }
    f->out[j] = mm208_sat(sum);
  }
  return 32;
}
#if UINTPTR_MAX == UINT32_MAX
_Static_assert(sizeof(fm245) == 96, "layout");
#endif
