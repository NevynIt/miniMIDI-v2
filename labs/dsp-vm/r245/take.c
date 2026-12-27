#include "fm.h"
static fm245 f;
static int16_t pcm[48000];
static uint32_t rows[1500][4];
uint32_t *history(void) { return rows[0]; }
int16_t *render(unsigned graph, unsigned depth, unsigned feedback) {
  if (graph > 2 || depth > 127 || feedback > 127)
    return 0;
  f = (fm245){.tables = {p229_wave, p229_pitch},
              .graph = graph,
              .depth = depth,
              .feedback = feedback};
  fw_midi notes[4] = {
      {144, 50, 100}, {145, 57, 90}, {146, 65, 84}, {147, 76, 80}};
  for (unsigned t = 0; t < 1500; t++) {
    fw_block b = {{t * 32, 48000, 32}, notes, 0};
    if (t < 600 && t % 150 == 0) {
      b.events = notes + t / 150;
      b.count = 1;
    }
    if (t == 1050) {
      for (int i = 0; i < 4; i++)
        notes[i].b = 0;
      b.count = 4;
    }
    f.out = pcm + t * 32;
    if (!pb245(&f, &b))
      return 0;
    rows[t][0] = f.voice[0].phase;
    rows[t][1] = f.voice[0].amp;
    rows[t][2] = f.voice[0].mod;
    rows[t][3] = 0;
    for (int i = 0; i < 4; i++)
      rows[t][3] += !!f.voice[i].velocity;
  }
  return pcm;
}
