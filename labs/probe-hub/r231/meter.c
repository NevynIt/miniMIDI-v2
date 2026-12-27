#include "meter.h"
bool meter_init(meter *m, mm_arena *a, const uint32_t wave[256]) {
  if (!m || !wave || !a)
    return false;
  mm_cell *p = mm_reserve(a, METER_N / FW_FRAMES);
  if (!p)
    return false;
  m->window = p;
  m->wave = wave;
  m->blocks = m->index = m->bin = 0;
  m->re = m->im = 0;
  return true;
}
void meter_generate(meter_source *s, const uint32_t wave[256], mm_cell *out) {
  for (unsigned i = 0; i < FW_FRAMES; i++) {
    out->pcm[i] = mm208_add(s->impulse, mm208_lookup(wave, s->phase));
    s->impulse = 0;
    s->phase += s->step;
    s->step += s->delta;
  }
}
static uint32_t magnitude(int32_t x) {
  return x < 0 ? (uint32_t)-x : (uint32_t)x;
}
static uint32_t root(uint32_t x) {
  uint32_t v = 0;
  for (uint32_t bit = 32768; bit; bit >>= 1) {
    uint32_t t = v | bit;
    if (t * t <= x)
      v = t;
  }
  return v;
}
meter_status meter_pb(meter *m, const mm_cell *in, meter_level *level) {
  uint32_t peak = 0, rails = 0;
  uint64_t energy = 0;
  bool capture = m->blocks < METER_N / FW_FRAMES;
  for (unsigned i = 0; i < FW_FRAMES; i++) {
    int32_t x = in->pcm[i];
    uint32_t v = magnitude(x);
    energy += v * v;
    if (v > peak)
      peak = v;
    rails += x == INT16_MIN || x == INT16_MAX;
    if (capture)
      m->window[m->blocks].pcm[i] = x;
  }
  if (capture)
    m->blocks++;
  *level = (meter_level){peak, root((uint32_t)(energy / FW_FRAMES)), rails};
  return capture ? METER_FILL : METER_FROZEN;
}
meter_status meter_rr(meter *m) {
  if (m->blocks < METER_N / FW_FRAMES)
    return METER_FILL;
  if (m->bin == METER_BINS)
    return METER_READY;
  for (unsigned i = 0; i < METER_SLICE; i++) {
    unsigned n = m->index++;
    int16_t x = m->window[n / FW_FRAMES].pcm[n % FW_FRAMES];
    unsigned j = (n * m->bin * 2u) & 255;
    m->re += mm208_product(x, mm208_signed(m->wave[(j + 64) & 255]));
    m->im -= mm208_product(x, mm208_signed(m->wave[j]));
  }
  if (m->index == METER_N) {
    uint32_t r = magnitude(m->re) / METER_N, i = magnitude(m->im) / METER_N;
    m->power[m->bin++] = r * r + i * i;
    m->index = 0;
    m->re = m->im = 0;
  }
  return m->bin == METER_BINS ? METER_READY : METER_MORE;
}
bool meter_rearm(meter *m) {
  if (m->bin != METER_BINS)
    return false;
  m->blocks = m->bin = 0;
  return true;
}
