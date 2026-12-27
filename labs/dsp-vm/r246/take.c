#include "additive.h"
static int16_t pcm[48000];
static uint32_t rows[1500][4];
uint32_t *history(void) { return rows[0]; }
int16_t *render(unsigned profile, unsigned partials, unsigned key) {
  if (key > 115 || key < 36 || profile > 2 || !partials || partials > 8)
    return 0;
  additive246 f = {.tables = {p229_wave, p229_pitch},
                   .profile = profile,
                   .partials = partials};
  fw_midi m[4] = {{144, key, 120},
                  {145, key + 4, 95},
                  {146, key + 7, 85},
                  {147, key + 12, 80}};
  for (unsigned i = 0; i < 1500; i++) {
    fw_block b = {{i * 32, 48000, 32}, m, 0};
    if (!i)
      b.count = 1;
    if (i == 750) {
      b.events = m + 1;
      b.count = 3;
    }
    if (i == 1250) {
      for (unsigned j = 0; j < 4; j++)
        m[j].b = 0;
      b.count = 4;
    }
    f.out = pcm + 32 * i;
    if (!pb246(&f, &b))
      return 0;
    rows[i][0] = f.voice[0].phase;
    rows[i][1] = f.voice[0].amp;
    rows[i][2] = rows[i][3] = 0;
    for (int j = 0; j < 4; j++)
      if (f.voice[j].velocity) {
        rows[i][2] += f.voice[j].count;
        rows[i][3]++;
      }
  }
  return pcm;
}
