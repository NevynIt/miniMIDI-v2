#include "mixed.h"
static int16_t pcm[48000];
static uint16_t trace[1500][4];
uint16_t *history(void) { return trace[0]; }
int16_t *render(unsigned pattern, unsigned gain, unsigned tone) {
  if (pattern > 1 || gain > 256 || tone > 1)
    return 0;
  mix267 m = {.gain = gain};
  unsigned phase = 0;
  const uint8_t velocity[2][8] = {{127, 40, 88, 48, 120, 40, 88, 64},
                                  {120, 0, 72, 112, 0, 64, 100, 0}};
  const unsigned pitch[] = {19685267, 29527900, 39370534, 37145600};
  for (unsigned i = 0; i < 1500; i++) {
    unsigned beat = i / 187;
    fw_midi event = {144, 60, velocity[pattern][beat % 8]};
    unsigned tick = i % 187;
    if (beat == 8)
      event.b = 0;
    if (tick == 144)
      event.status = 128;
    fw_block b = {{32 * i, 48000, 32}, &event, tick == 0 || tick == 144};
    for (unsigned j = 0; j < 32; j++) {
      phase += pitch[beat % 4];
      int x = phase >> 16;
      m.input.pcm[j] =
          tone ? x - 32768 : (x < 32768 ? x : 65535 - x) * 2 - 32768;
    }
    if (mix_pb267(&m, &b) != 32)
      return 0;
    trace[i][0] = m.velocity;
    trace[i][1] = m.gain;
    trace[i][2] = m.peak;
    trace[i][3] = m.meter.b;
    for (unsigned j = 0; j < 32; j++)
      pcm[i * 32 + j] = m.output.pcm[j];
  }
  return pcm;
}
