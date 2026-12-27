#include "numeric208.h"
#include "room.h"
static _Alignas(64) mm_cell cells[CELLS265];
static int16_t pcm[96000];
static uint32_t rows[3000][3];
uint32_t *history(void) { return rows[0]; }
int16_t *render(unsigned mix, unsigned decay, unsigned mute) {
  if (mix > 2 || decay > 90 || mute > 1)
    return 0;
  room265 r = {.decay = decay * 32768 / 100};
  mm_arena a;
  if (!mm_init(&a, cells, CELLS265) || !prepare265(&r, &a))
    return 0;
  unsigned phase = 0;
  for (unsigned n = 0; n < 3000; n++) {
    int16_t left[32], right[32], wet[32];
    fw_block b = {{n * 32, 48000, 32}, 0, 0};
    for (unsigned j = 0; j < 32; j++) {
      unsigned t = n * 32 + j;
      int u = t % 8000;
      phase += t < 8000 ? 19685267u : t < 16000 ? 29527900u : 37145600u;
      int x = ((int)(phase >> 16) - 32768) * (8000 - u) / 20000;
      left[j] = t < 8000 || (t >= 16000 && t < 24000) ? x : 0;
      right[j] = t >= 8000 && t < 16000 ? x : 0;
    }
    r.send[0] = n < 750 ? left : 0;
    r.send[1] = n < 750 ? right : 0;
    r.out = wet;
    r.mute = mute && n >= 750 && n < 1000;
    if (!pb265(&r, &b))
      return 0;
    unsigned peak = 0;
    for (unsigned j = 0; j < 32; j++) {
      int x = left[j] + right[j], y = wet[j];
      unsigned mag = y < 0 ? -y : y;
      if (mag > peak)
        peak = mag;
      pcm[32 * n + j] = mix == 0 ? x : mix == 1 ? mm208_sat(x + y) : y;
    }
    rows[n][0] = n < 750;
    rows[n][1] = r.mute;
    rows[n][2] = peak;
  }
  return pcm;
}
