#include "kit.h"
static int16_t pcm[48000];
static uint32_t rows[1500][3];
static uint8_t sample[12288];
uint32_t *history(void) { return rows[0]; }
// Original snare asset made once during preparation, no runtime synthesis.
void prepare248(kit248 *k) {
  uint32_t x = 17;
  for (unsigned i = 0; i < 6144; i++) {
    x = x * 1664525u + 1013904223u;
    int n =
        mm208_signed(x >> 16) / 2 + mm208_lookup(p229_wave, i * 17000912u) / 2;
    pack230(sample + 2 * i, 2, n * (6144 - (int)i) / 6144);
  }
  k->snare = (view230){sample, sizeof sample, 6144, 2, 1, 0};
}
int16_t *render(unsigned choke, unsigned trim, unsigned seed) {
  if (choke > 1 || trim > 100)
    return 0;
  kit248 k = {.wave = p229_wave, .trim = {75, 90, 36, trim}, .choke = choke};
  prepare248(&k);
  reset248(&k, seed);
  for (unsigned t = 0; t < 1500; t++) {
    fw_midi events[4];
    fw_block b = {{32 * t, 48000, 32}, events, 0};
    if (t == 0 || t == 750 || t == 1125)
      events[b.count++] = (fw_midi){153, 36, 110};
    if (t == 375 || t == 1125)
      events[b.count++] = (fw_midi){153, 38, 124};
    if (t == 0 || t == 750)
      events[b.count++] = (fw_midi){153, 46, 99};
    if (t == 188 || t == 563 || t == 938 || t == 1313)
      events[b.count++] = (fw_midi){153, 42, 110};
    k.out = pcm + t * 32;
    if (!pb248(&k, &b))
      return 0;
    rows[t][0] = 0;
    for (unsigned i = 0; i < 4; i++)
      if (k.hit[i].velocity)
        rows[t][0] |= 1u << i;
    rows[t][1] = k.cuts;
    rows[t][2] = k.hit[3].velocity ? k.hit[3].level : 0;
  }
  return pcm;
}
