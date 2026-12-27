#include "mix.h"
#include "numeric208.h"
#if MM208_VERSION != 1
#error requires numeric208 v1
#endif

static int valid(int32_t g) { return g >= -P03_ONE && g <= P03_ONE; }

int p03_pan(int32_t level, unsigned pan, int32_t pair[2]) {
  if (!pair || !valid(level) || pan > 127)
    return P03_GAIN;
  // Studio linear balance, rounded symmetrically for signed gains.
  int32_t v = level < 0 ? -level : level;
  int32_t l = pan <= 64 ? v : (v * (127 - (int)pan) + 31) / 63;
  int32_t r = pan >= 64 ? v : (v * (int)pan + 32) / 64;
  pair[0] = level < 0 ? -l : l;
  pair[1] = level < 0 ? -r : r;
  return P03_OK;
}
int32_t p03_ramp(int32_t from, int32_t to, unsigned sample) {
  return from + (to - from) * (int32_t)(sample + 1) / (int32_t)FW_FRAMES;
}
uint16_t p03_peak(int16_t x) { return (uint16_t)(x < 0 ? -(int32_t)x : x); }

uint32_t p03_process(p03_mix *m) {
  if (!m || !m->inputs || m->inputs > P03_IN || !m->outputs ||
      m->outputs > P03_OUT)
    return P03_LAYOUT;
  for (unsigned i = 0; i < m->inputs; i++)
    if (!m->input[i])
      return P03_LAYOUT;
  for (unsigned o = 0; o < m->outputs; o++) {
    if (!m->output[o])
      return P03_LAYOUT;
    for (unsigned j = 0; j < o; j++)
      if (m->output[j] == m->output[o])
        return P03_LAYOUT;
    for (unsigned i = 0; i < m->inputs; i++) {
      if (m->input[i] == m->output[o])
        return P03_LAYOUT;
      if (!valid(m->target[o][i]) || !valid(m->current[o][i]))
        return P03_GAIN;
    }
  }
  for (unsigned i = 0; i < m->inputs; i++)
    m->pre[i] = 0;
  for (unsigned o = 0; o < m->outputs; o++)
    m->peak[o] = m->clips[o] = 0;
  for (unsigned f = 0; f < FW_FRAMES; f++) {
    int32_t sum[P03_OUT];
    for (unsigned i = 0; i < m->inputs; i++) {
      int16_t x = m->input[i][f];
      uint16_t magnitude = p03_peak(x);
      if (magnitude > m->pre[i])
        m->pre[i] = magnitude;
      for (unsigned o = 0; o < m->outputs; o++) {
        int32_t g = p03_ramp(m->current[o][i], m->target[o][i], f);
        int32_t y = g == P03_ONE ? x : mm208_product(x, (int16_t)g);
        if (m->muted & (1u << i))
          y = 0;
        if (i == 0)
          sum[o] = y;
        else
          sum[o] += y;
      }
    }
    for (unsigned o = 0; o < m->outputs; o++) {
      int16_t y = mm208_sat(sum[o]);
      m->output[o][f] = y;
      m->clips[o] += sum[o] != y;
      uint16_t magnitude = p03_peak(y);
      if (magnitude > m->peak[o])
        m->peak[o] = magnitude;
    }
  }
  for (unsigned o = 0; o < m->outputs; o++)
    for (unsigned i = 0; i < m->inputs; i++)
      m->current[o][i] = m->target[o][i];
  return P03_OK;
}
uint32_t p03_pb(void *state, const fw_block *b) {
  if (!b || b->clock.frames != FW_FRAMES || !b->clock.rate ||
      b->clock.first % FW_FRAMES)
    return P03_CLOCK;
  return p03_process(state);
}
