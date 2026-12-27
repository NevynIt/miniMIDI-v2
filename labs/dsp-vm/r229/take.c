#include "synth.h"
static p229 p;
static int16_t pcm[48000];
static uint16_t levels[1500];
static uint8_t voices[1500];
static fw_midi chord[] = {{144, 50, 100}, {144, 57, 90}, {144, 62, 107},
                          {144, 65, 88},  {144, 69, 92}, {144, 76, 80}};
uint16_t *envelope(void) { return levels; }
uint8_t *active(void) { return voices; }
int16_t *render(unsigned colour, unsigned cutoff, unsigned count) {
  if (colour > 127 || cutoff > 127 || !count || count > 6)
    return 0;
  p229_init(&p, (p229_tables){p229_wave, p229_pitch});
  p.state.colour = colour;
  p.state.cutoff = cutoff;
  for (unsigned n = 0; n < 1500; n++) {
    fw_block b = {{n * 32, 48000, 32}, 0, 0};
    fw_midi notes[4];
    if (n % 100 == 0 && n / 100 < count) {
      b.events = &chord[n / 100];
      b.count = 1;
    }
    if (n == 1000 || n == 1001) {
      for (unsigned i = (n - 1000) * 4; i < count && b.count < 4; i++) {
        notes[b.count++] = (fw_midi){128, chord[i].a, 0};
      }
      b.events = notes;
    }
    p.output = pcm + 32 * n;
    if (p229_pb(&p, &b) != 32)
      return 0;
    levels[n] = p.state.voices[0].level;
    voices[n] = 0;
    for (int i = 0; i < 6; i++)
      voices[n] += !!p.state.voices[i].velocity;
  }
  return pcm;
}
