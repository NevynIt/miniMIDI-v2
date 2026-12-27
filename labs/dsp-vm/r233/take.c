#include "cv.h"
#include <math.h>
static int16_t pcm[48000], rows[48000][6];
int16_t *history(void) { return rows[0]; }
int16_t *render(unsigned root, unsigned zero, unsigned length) {
  if (root > 103 || zero > 127 || length < 1 || length > 11999)
    return 0;
  cv233 s = {.zero = zero};
  hc_port port = {0};
  hc_cal cal = {1, 768, 64768, -10000000, 10000000};
  if (hc_attach(&port, 1, 1, 48000) != HC_OK)
    return 0;
  reverse233 r = {.zero = zero, .pitch = zero};
  unsigned step = 0, phase = 0;
  int env = 0, last = -1, gate = 0, clock = 0;
  const int melody[] = {0, 7, 12, 24};
  for (unsigned t = 0; t < 48000; t += 32) {
    fw_block b = {{t, 48000, 32}, 0, 0};
    mc_window w = {.clock = b.clock}, out = {.clock = b.clock};
    uint8_t offsets[16], back[16];
    for (unsigned j = 0; j < 32; j++) {
      unsigned n = t + j, k = n % 12000;
      int note = root + melody[n / 12000];
      if (!k || k == length) {
        offsets[w.count] = j;
        w.event[w.count++] = (mc_event){0, {k ? 128 : 144, note, 100}};
      }
      if (n % 1000 == 0) {
        offsets[w.count] = j;
        w.event[w.count++] = (mc_event){0, {248, 0, 0}};
      }
    }
    s.in = &w;
    s.offset = offsets;
    if (!pb233(&s, &b))
      return 0;
    for (unsigned j = 0; j < 32; j++) {
      int16_t *row = rows[t + j];
      for (int i = 0; i < 4; i++)
        row[i] = s.lane[i].pcm[j];
      unsigned code = dac233(row[0], 1536, 62976);
      for (int i = 0; i < 3; i++) {
        int v = i ? !!row[i == 1 ? 1 : 3] : row[0];
        int *old = i ? (i == 1 ? &gate : &clock) : &last;
        if (*old == v)
          continue;
        *old = v;
        int adc = 32768 + ((int)code - 32256) * 3200 / 6144;
        hc_report report = {
            1, j, i ? HC_GATE : HC_CV, i ? i - 1 : 0, i ? v : adc, 0, 0};
        hc_batch batch;
        if (hc_input(&port, &b.clock, report, &cal, &batch) != HC_OK)
          return 0;
        for (unsigned a = 0; a < batch.count; a++)
          if (back233(&r, &batch.events[a], &out, back) < 0)
            return 0;
      }
      row[4] = r.active ? r.held : -1;
      row[5] = code - 32256;

      if (r.active && (j + t) % 12000 == 0)
        step = (unsigned)(39370534.0 * exp2((r.held - 69) / 12.0));
      env = r.active ? (env < 120 ? env + 1 : 120) : (env ? env - 1 : 0);
      phase += step;
      int x = phase >> 16;
      pcm[t + j] = ((x < 32768 ? x : 65535 - x) * 2 - 32768) * env / 180;
    }
  }
  return pcm;
}
