// Standalone fixture only. Two independent tones, one external delay return.
// Output pairs L/R and isolated dry/wet are four mono P03 destinations.
#include "mix.h"
#include <stdint.h>
static p03_mix mix;
static mm_cell dry, wet, bed, out[4];
static int16_t delay[12000];
static uint32_t phase, low, frame;
static unsigned pos;
static const unsigned notes[] = {146, 220, 293, 349, 329, 220, 174, 261,
                                 116, 174, 261, 349, 130, 196, 329, 392};
static int triangle(uint32_t p) {
  int h = (int)(p >> 16);
  return (h < 32768 ? h : 65535 - h) - 16384;
}
void restart(void) {
  frame = phase = low = pos = 0;
  for (unsigned i = 0; i < 12000; i++)
    delay[i] = 0;
  for (unsigned o = 0; o < 4; o++) {
    mix.output[o] = out[o].pcm;
    for (unsigned i = 0; i < 16; i++)
      mix.current[o][i] = 0;
  }
  mix.inputs = 16;
  mix.outputs = 4;
  mix.input[1] = wet.pcm;
  mix.input[2] = bed.pcm;
  for (unsigned i = 0; i < 16; i++)
    if (i != 1 && i != 2)
      mix.input[i] = dry.pcm;
}
int render(unsigned gain, unsigned pan, unsigned send, unsigned mute,
           unsigned stack) {
  if (gain > 100 || send > 100 || pan > 127 || stack > 1)
    return 1;
  int32_t main[2], fx[2];
  p03_pan((int)gain * 32768 / 100, pan, main);
  p03_pan((int)send * 32768 / 100, 127 - pan, fx);
  mix.muted = (uint16_t)mute;
  for (unsigned o = 0; o < 4; o++) {
    mix.target[o][0] = o < 2 ? main[o] : o == 2 ? main[0] : 0;
    mix.target[o][1] = o < 2 ? fx[o] : o == 3 ? fx[0] : 0;
    mix.target[o][2] = o < 2 ? 18000 : 0;
    for (unsigned i = 3; i < 16; i++)
      mix.target[o][i] = stack && o < 2 ? main[o] : 0;
  }
  for (unsigned i = 0; i < 32; i++, frame++) {
    unsigned k = frame / 12000 % 16, n = frame % 12000;
    phase += notes[k] * 89478u;
    low += (k < 8 ? 73u : k < 12 ? 58u : 65u) * 89478u;
    int env = n < 180 ? (int)n * 50 : n < 9180 ? 9180 - (int)n : 0;
    dry.pcm[i] = (int16_t)(triangle(phase) * env / 14000);
    wet.pcm[i] = delay[pos];
    delay[pos] = (int16_t)(dry.pcm[i] + wet.pcm[i] / 2);
    if (++pos == 12000)
      pos = 0;
    bed.pcm[i] = (int16_t)(triangle(low) / 3);
  }
  fw_block b = {{frame - 32, 48000, 32}, 0, 0};
  return (int)p03_pb(&mix, &b);
}
int16_t *samples(void) { return out[0].pcm; }
unsigned meter(unsigned index) {
  if (index < 4)
    return mix.peak[index];
  if (index < 8)
    return mix.clips[index - 4];
  return index < 24 ? mix.pre[index - 8] : 0;
}
#ifndef __wasm__
#include <stdio.h>
int main(void) {
  for (unsigned mode = 0; mode < 4; mode++) {
    restart();
    for (unsigned b = 0; b < 6000; b++) {
      if (render(88, mode == 1 ? 127 : 40, 65, mode == 2 ? 1 : 0, mode == 3))
        return 1;
      fwrite(out, sizeof out, 1, stdout);
      for (unsigned j = 0; j < 11; j++) {
        uint32_t v = meter(j);
        fwrite(&v, 4, 1, stdout);
      }
    }
  }
}
#endif
