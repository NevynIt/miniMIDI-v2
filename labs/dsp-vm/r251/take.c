#include "level.h"
static int16_t pcm[96000];
static int32_t rows[3000][3];
int32_t *history(void) { return rows[0]; }
static int tri(unsigned phase) {
  int x = phase >> 16;
  return (x < 32768 ? x : 65535 - x) * 2 - 32768;
}
int16_t *render(unsigned mode, unsigned gain, unsigned dry) {
  if (mode < 1 || mode > 5 || gain > 100 || dry > 1)
    return 0;
  int16_t x[32], mod[32], y[32];
  level251 s = {x, mod, y, 512, 16, 0, mode};
  unsigned phase = 0, carrier = 0;
  const unsigned pitch[] = {19685267, 29527900, 37145600, 39370534};
  for (unsigned n = 0; n < 3000; n++) {
    fw_block b = {{n * 32, 48000, 32}, 0, 0};
    for (unsigned j = 0; j < 32; j++) {
      unsigned t = n * 32 + j;
      phase += pitch[(t / 12000) % 4];
      carrier += mode == RING251 ? 9842633 : 447392;
      int env = 12000 - (int)(t % 12000);
      x[j] = tri(phase) * env / 12000 * (int)gain / 100;
      mod[j] = tri(carrier);
    }
    if (pb251(&s, &b) != 32)
      return 0;
    int in = 0, out = 0;
    for (unsigned j = 0; j < 32; j++) {
      int a = x[j] < 0 ? -x[j] : x[j], z = y[j] < 0 ? -y[j] : y[j];
      if (a > in)
        in = a;
      if (z > out)
        out = z;
      pcm[n * 32 + j] = dry ? x[j] : y[j];
    }
    rows[n][0] = in;
    rows[n][1] = out;
    rows[n][2] = s.reduction;
  }
  return pcm;
}
