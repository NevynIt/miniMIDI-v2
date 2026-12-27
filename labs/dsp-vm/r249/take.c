#include "keys.h"
static int16_t pcm[48000];
static uint8_t trace[1500][4];
uint8_t *history(void) { return &trace[0][0]; }
int16_t *render(unsigned colour, unsigned start, unsigned stop) {
  if (colour > 127 || start > stop || stop > 1000)
    return 0;
  keys249 a = {.tables = {p229_wave, p229_pitch}, .colour = 7, .cutoff = 58},
          b = {.tables = {p229_wave, p229_pitch},
               .colour = colour,
               .cutoff = 116};
  rack249 r = {.layers = {{fm249, &a}, {fm249, &b}}};
  unsigned keys[] = {50, 57, 62, 65, 69, 76};
  for (unsigned t = 0; t < 1500; t++) {
    if (!activate249(&r, t >= start && t < stop ? 3 : 1))
      return 0;
    fw_midi m[4];
    fw_block block = {{32 * t, 48000, 32}, m, 0};
    if (t % 140 == 0 && t < 840)
      m[block.count++] = (fw_midi){144, keys[t / 140], 100};
    if (t == 1000 || t == 1001)
      for (unsigned j = (t - 1000) * 4; j < 6 && block.count < 4; j++)
        m[block.count++] = (fw_midi){128, keys[j], 0};
    if (!play249(&r, &block, pcm + t * 32))
      return 0;
    trace[t][0] = trace[t][1] = trace[t][2] = 0;
    for (unsigned j = 0; j < r.used; j++) {
      trace[t][r.notes[j].layer]++;
      trace[t][2] += r.notes[j].tail;
    }
    trace[t][3] = r.steals;
  }
  return pcm;
}
