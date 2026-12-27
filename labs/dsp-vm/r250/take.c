#include "delay.h"
static _Alignas(64) mm_cell cells[512];
static int16_t pcm[48000];
static uint32_t trace[1500][3];
uint32_t *history(void) { return trace[0]; }
int16_t *render(unsigned mode, unsigned feedback, unsigned shift) {
  if (mode > 2 || feedback > 95 || shift > 1)
    return 0;
  mm_arena a;
  int16_t in[32];
  delay250 d = {.input = in,
                .feedback = (int)feedback * 32768 / 100,
                .wet = mode ? 16384 : 13500};
  if (!mm_init(&a, cells, 512) || !bind250(&d, &a, 512))
    return 0;
  unsigned base = mode == 0 ? 7200 : mode == 1 ? 590 : 10;
  d.taps = (taps250){base << 16, 178957,
                     mode == 1   ? 342
                     : mode == 2 ? 115
                                 : 0,
                     mode};
  unsigned phase = 0;
  for (unsigned n = 0; n < 1500; n++) {
    if (shift && n == 600)
      d.taps.base = (base * 2) << 16;
    fw_block b = {{n * 32, 48000, 32}, 0, 0};
    for (unsigned i = 0; i < 32; i++) {
      unsigned t = n * 32 + i;
      int env = 0;
      if (t < 24000) {
        unsigned k = t / 8000;
        phase += (unsigned[]){19685267, 29527900, 37145600}[k];
        env = 8000 - t % 8000;
      }
      int x = (int)(phase >> 16) - 32768;
      in[i] = x * env / 18000;
    }
    d.output = pcm + 32 * n;
    trace[n][0] = d.head;
    trace[n][1] = d.phase;
    trace[n][2] = d.taps.base >> 16;
    if (!pb250(&d, &b))
      return 0;
  }
  return pcm;
}
