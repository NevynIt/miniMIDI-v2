#include "mod.h"
#include "numeric208.h"
_Static_assert(FW_FRAMES == 32 && MM_MEMORY_VERSION == 1 && FW_VERSION == 1 &&
                   MM208_VERSION == 1,
               "ABI");
void reset227(mod227 *m, uint32_t phase) {
  m->state.phase = phase;
  m->state.level = m->state.last = 0;
  m->state.gate = 0;
}
int16_t curve227(int16_t x) {
  return mm208_mul(x, x < 0 ? mm208_sat(-(int32_t)x) : x);
}
int16_t slew227(int16_t from, int16_t to, uint16_t up, uint16_t down) {
  int delta = (int)to - from;
  return (int16_t)(from + (delta > up           ? up
                           : delta < -(int)down ? -(int)down
                                                : delta));
}
uint32_t pb227(void *ctx, const fw_block *b) {
  mod227 *m = ctx;
  if (!m || !m->output || !b || b->clock.rate != 48000 ||
      b->clock.frames != 32 || b->count)
    return 0;
  const config227 *c = &m->cfg;
  if (c->source > INPUT227 || c->hold > 1 || c->curve > 1 ||
      c->step > 0x80000000u || !c->attack || !c->release || !c->slew ||
      c->low >= c->high || c->high > 32767 ||
      (c->source == SINE227 && !m->wave) ||
      (c->source >= FOLLOW227 && !m->input))
    return 0;
  state227 *s = &m->state;
  for (unsigned i = 0; i < 32; i++) {
    int16_t x;
    int16_t pulse = s->phase < c->width ? 32767 : 0;
    if (c->source == SINE227)
      x = mm208_lookup(m->wave, s->phase);
    else if (c->source == PULSE227)
      x = pulse;
    else if (c->source == INPUT227)
      x = m->input[i];
    else {
      int16_t target = pulse;
      if (c->source == FOLLOW227) {
        int v = m->input[i];
        target = mm208_sat(v < 0 ? -v : v);
      }
      x = s->level = slew227(s->level, target, c->attack, c->release);
    }
    if (x >= c->high)
      s->gate = 1;
    else if (x <= c->low)
      s->gate = 0;
    s->phase += c->step;
    if (c->curve)
      x = curve227(x);
    int16_t goal = mm208_add(c->offset, mm208_mul(x, c->depth));
    s->last = slew227(s->last, goal, c->slew, c->slew);
    m->output[i] = c->hold && i ? m->output[0] : s->last;
  }
  return 32;
}
#if UINTPTR_MAX==UINT32_MAX
_Static_assert(sizeof(mod227)==52,"Arm layout");
#endif
