#include "delay.h"
#include "numeric208.h"
_Static_assert(FW_FRAMES == 32 && MM_MEMORY_VERSION == 1 &&
                   PCM230_VERSION == 1 && MM208_VERSION == 1,
               "ABI");
bool bind250(delay250 *d, mm_arena *a, unsigned cells) {
  if (!d || !a || !cells || cells > MAX_CELLS250 || (cells & (cells - 1)))
    return false;
  mm_cell *ring = mm_reserve(a, cells);
  if (!ring)
    return false;
  d->ring = ring;
  d->cells = cells;
  d->head = d->phase = d->started = 0;
  return true;
}
static int16_t read_at(const delay250 *d, uint32_t delay, unsigned mask) {
  unsigned i = (d->head - (delay >> 16)) & mask;
  int16_t x = d->ring[i >> 5].pcm[i & 31];
  if (!(delay & 65535))
    return x;
  i = (i - 1) & mask;
  return linear230(x, d->ring[i >> 5].pcm[i & 31], (uint16_t)delay);
}
static int16_t tap(const delay250 *d, const taps250 *t, unsigned mask) {
  if (!t->mode)
    return read_at(d, t->base, mask);
  unsigned triangle = (d->phase < 0x80000000u ? d->phase : ~d->phase) >> 15;
  unsigned shift = t->depth * triangle;
  int16_t x = read_at(d, t->base + shift, mask);
  if (t->mode == FLANGE250)
    return x;
  return linear230(x, read_at(d, t->base + (t->depth << 16) - shift, mask),
                   32768);
}
uint32_t pb250(void *ctx, const fw_block *b) {
  delay250 *d = ctx;
  if (!d || !b || !d->input || !d->output || !d->ring || !d->cells ||
      d->cells > MAX_CELLS250 || (d->cells & (d->cells - 1)) ||
      b->clock.frames != 32 || b->clock.rate != 48000 || b->count ||
      d->wet > 32768 || d->feedback > 32000 || d->feedback < -32000)
    return 0;
  taps250 *t = &d->taps, *old = &d->previous;
  unsigned mask = d->cells * 32 - 1;
  if (t->mode > FLANGE250 || t->base < 65536 || t->base > ((mask + 1) << 16) ||
      t->depth > ((((mask + 1) << 16) - t->base) >> 16) ||
      t->step > 0x80000000u || d->head > mask)
    return 0;
  bool change = d->started && (t->base != old->base || t->depth != old->depth ||
                               t->mode != old->mode);
  for (unsigned i = 0; i < 32; i++) {
    int16_t x = d->input[i], wet = tap(d, t, mask);
    if (change && i < 31)
      wet = linear230(tap(d, old, mask), wet, (i + 1) * 2048);
    // Round toward zero so a decaying feedback loop cannot stick at one LSB.
    int32_t fb = ((int32_t)wet * d->feedback) / 32768;
    d->ring[d->head >> 5].pcm[d->head & 31] = mm208_sat(x + fb);
    d->output[i] = d->wet == 32768 ? wet : linear230(x, wet, d->wet * 2);
    d->head = (d->head + 1) & mask;
    d->phase += t->step;
  }
  old->mode = t->mode;
  old->depth = t->depth;
  old->base = t->base;
  d->started = 1;
  return 32;
}
