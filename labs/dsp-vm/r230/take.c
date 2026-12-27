#include "pcm.h"
// A variable-rate stereo miniature. Triangle tones with plucked envelopes.
static uint8_t clip[48000 * 6];
static int16_t pcm[48000];
static uint32_t trace[1500][2];
uint32_t *history(void) { return trace[0]; }
static void make(unsigned w, unsigned hz) {
  int span = hz / 4;
  const unsigned steps[] = {536, 674, 803, 1072};
  for (unsigned i = 0; i < hz; i++)
    for (unsigned c = 0; c < 2; c++) {
      unsigned t = i % span;
      int x =
          (t * ((steps[(i / span + 2 * c) % 4] * 32000 + hz / 2) / hz)) & 65535;
      if (x > 32767)
        x = 65535 - x;
      int y = (x - 16384) * (span - (int)t) / span;
      pack230(clip + (i * 2 + c) * w, w, (int16_t)y);
    }
}
int16_t *render(unsigned pitch, unsigned channel, unsigned hz) {
  if ((hz != 24000 && hz != 32000 && hz != 48000) || channel > 2)
    return 0;
  unsigned width = hz == 24000 ? 2 : 3;
  make(width, hz);
  stream230 s = {.src = {clip, hz * 2 * width, hz, width, 2, channel},
                 .step = ratio230(hz, 48000, pitch),
                 .loop_end = hz};
  for (unsigned i = 0; i < 1500; i++) {
    fw_block block = {{i * 32, 48000, 32}, 0, 0};
    s.out = pcm + i * 32;
    trace[i][0] = s.pos;
    trace[i][1] = s.frac;
    if (!pb230(&s, &block))
      return 0;
  }
  return pcm;
}
