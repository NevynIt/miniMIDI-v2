#include "cv.h"
_Static_assert(MC_VERSION == 1 && HC_VERSION == 1 && MM_MEMORY_VERSION == 1 &&
                   MC_EVENTS == 16,
               "ABI");
uint32_t pb233(void *ctx, const fw_block *b) {
  cv233 *s = ctx;
  if (!s || !b || b->count || !s->in || s->zero > 127)
    return 0;
  const mc_window *w = s->in;
  if (w->count > MC_EVENTS || w->clock.first != b->clock.first ||
      b->clock.frames != 32 || w->clock.frames != 32 ||
      w->clock.rate != 48000 || b->clock.rate != 48000)
    return 0;
  for (unsigned i = 0; i < w->count; i++)
    if ((s->offset &&
         (s->offset[i] >= 32 || (i && s->offset[i] < s->offset[i - 1]))) ||
        w->event[i].data.a > 127 || w->event[i].data.b > 127)
      return 0;
  unsigned i = 0;
  for (unsigned j = 0; j < 32; j++) {
    while (i < w->count && (!s->offset || s->offset[i] == j)) {
      const mc_event *e = &w->event[i++];
      if (e->cable)
        continue;
      fw_midi m = e->data;
      if (m.status == 0xf8)
        s->clock = 48;
      else if (m.status == 0x90 && m.b) {
        int d = (int)m.a - s->zero;
        s->pitch = (d > 60 ? 60 : d < -60 ? -60 : d) * 512;
        s->note = m.a;
        s->gate = 1;
        s->trig = 48;
      } else if ((m.status == 0x80 || m.status == 0x90) && m.a == s->note) {
        s->gate = s->trig = 0;
      } else if ((m.status == 0xb0 && (m.a == 120 || m.a == 123)) ||
                 m.status == 255) {
        s->gate = s->clock = s->trig = 0;
        s->pitch = 0;
      };
    }
    s->lane[0].pcm[j] = s->pitch;
    s->lane[1].pcm[j] = s->gate ? 32767 : 0;
    s->lane[2].pcm[j] = s->trig ? 32767 : 0;
    s->lane[3].pcm[j] = s->clock ? 32767 : 0;
    if (s->trig)
      s->trig--;
    if (s->clock)
      s->clock--;
  }
  return 32;
}
uint16_t dac233(int16_t pitch, uint16_t lo, uint16_t hi) {
  int p = pitch > 30720 ? 30720 : pitch < -30720 ? -30720 : pitch;
  return hi <= lo ? 0
                  : lo + ((uint32_t)(p + 30720) * (hi - lo) + 30720) / 61440;
}
int back233(reverse233 *s, const hc_event *e, mc_window *w,
            uint8_t offsets[MC_EVENTS]) {
  if (!s || !e || !w || !offsets || s->zero > 127 || w->clock.frames != 32 ||
      w->clock.rate != 48000 || e->frame < w->clock.first ||
      e->frame - w->clock.first >= 32 || w->count > MC_EVENTS)
    return -1;
  unsigned off = e->frame - w->clock.first;
  if (w->count && off < offsets[w->count - 1])
    return -1;
  if (e->kind == HC_CV && e->id == 0 && e->unit == HC_UV && e->calibration) {
    int v = e->value;
    if (v < -10000000 || v > 10000000)
      return -1;
    int n = s->zero + (12 * v + (v < 0 ? -500000 : 500000)) / 1000000;
    s->pitch = n < 0 ? 0 : n > 127 ? 127 : n;
    return 0;
  }
  if (e->kind != HC_GATE || e->id > 1 || e->unit != HC_BOOL ||
      (e->action != HC_UP && e->action != HC_DOWN))
    return -1;
  int on = e->action == HC_DOWN;
  if (e->id ? !on : on == s->active)
    return 0;
  if (w->count == MC_EVENTS)
    return -1;
  fw_midi m = {0xf8, 0, 0};
  if (!e->id) {
    if (on)
      s->held = s->pitch;
    s->active = on;
    m = (fw_midi){on ? 0x90 : 0x80, s->held, on ? 100 : 0};
  }
  offsets[w->count] = off;
  w->event[w->count++] = (mc_event){0, m};
  return 1;
}
