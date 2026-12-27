#include "fixture.h"
static fixture247 f;
static int16_t pcm[48000];
static uint32_t trace[1500][4];
uint32_t *history(void) { return trace[0]; }
int16_t *render(unsigned key, unsigned velocity, unsigned missing) {
  if (key < 57 || key > 81 || !velocity || velocity > 127 || missing > 2 ||
      !load247(&f))
    return 0;
  player247 p = {.zones = f.zones, .count = 4, .ready = missing == 1 ? 13 : 15};
  for (unsigned t = 0; t < 1500; t++) {
    fw_midi m[3];
    fw_block b = {{32 * t, 48000, 32}, m, 0};
    if (t == 0 || t == 150 || t == 300)
      m[b.count++] = (fw_midi){144,
                               key + (t == 0     ? 0
                                      : t == 150 ? 7
                                                 : 12),
                               velocity};
    if (t == 600 && missing == 2)
      p.ready = 13;
    if (t == 1050) {
      m[0] = (fw_midi){128, key, 0};
      m[1] = (fw_midi){128, key + 7, 0};
      m[2] = (fw_midi){128, key + 12, 0};
      b.count = 3;
    }
    p.out = pcm + t * 32;
    if (pb247(&p, &b) != 32)
      return 0;
    trace[t][0] = trace[t][1] = trace[t][2] = 0;
    for (unsigned i = 0; i < 6; i++)
      if (p.voices[i].velocity) {
        trace[t][p.voices[i].zone]++;
        if (!i)
          trace[t][2] = p.voices[i].pos;
      }
    trace[t][3] = p.misses;
  }
  return pcm;
}
