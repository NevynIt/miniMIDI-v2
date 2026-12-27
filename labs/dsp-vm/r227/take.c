#include "mod.h"
#include "numeric208.h"
const uint32_t wave227[256] = {
#include "wave.inc"
};
static int16_t pcm[48000], motion[48000];
static uint32_t trace[1500][3];
uint32_t *history(void) { return trace[0]; }
int16_t *values(void) { return motion; }
// Simulated CC destination. Observe once per window and suppress repeats.
int stub227(int16_t x, int *previous) {
  int next = x <= 0 ? 0 : ((int)x * 127 + 16384) >> 15;
  if (next == *previous)
    return -1;
  *previous = next;
  return next;
}
int16_t *render(unsigned src, unsigned hz, unsigned held, unsigned curve,
                unsigned slew) {
  if (src > 3 || hz < 1 || hz > 32 || held > 1 || curve > 1 || !slew ||
      slew > 65535)
    return 0;
  config227 cfg = {((uint64_t)hz * 4294967296ULL + 24000) / 48000,
                   0x50000000u,
                   src ? 30000 : 16000,
                   src ? 1500 : 16000,
                   96,
                   10,
                   slew,
                   4000,
                   10000,
                   src,
                   held,
                   curve};
  mod227 m = {.cfg = cfg, .wave = wave227};
  int16_t drum[32];
  int prev = -1;
  for (unsigned n = 0; n < 1500; n++) {
    fw_block b = {{n * 32, 48000, 32}, 0, 0};
    for (unsigned i = 0; i < 32; i++) {
      unsigned t = n * 32 + i;
      int env = 32767 - (int)(((uint64_t)t * hz) % 48000) * 6;
      drum[i] =
          env > 0 ? mm208_mul(env, mm208_lookup(wave227, t * 10737418u)) : 0;
    }
    m.input = drum;
    m.output = motion + n * 32;
    if (!pb227(&m, &b))
      return 0;
    trace[n][0] = m.state.phase;
    trace[n][1] = m.state.gate;
    stub227(m.output[0], &prev);
    trace[n][2] = prev;
    for (unsigned i = 0; i < 32; i++) {
      unsigned t = n * 32 + i;
      int x = mm208_lookup(wave227, t * 19685267u) / 2 +
              mm208_lookup(wave227, t * 29527900u) / 3;
      pcm[t] = mm208_mul(x, m.output[i]);
    }
  }
  return pcm;
}
