#include "vm.h"
extern const program266 gate;
static int32_t trace[5][6];
static int16_t pcm[48000];
int16_t *audio(void) { return pcm; }
int32_t *render(unsigned cc, unsigned bad) {
  if (cc > 127)
    return 0;
  program266 p = gate;
  if (bad == 1)
    p.code[1].b = 1;
  if (bad == 2)
    p.code[3].a = 12;
  if (bad == 3)
    p.code[2].b = 131;
  bound266 limit;
  trace[0][0] = check266(&p, &limit);
  if (trace[0][0])
    return trace[0];
  vm266 v = {0};
  fw_midi events[4] = {
      {144, 60, 95}, {176, 74, cc}, {144, 67, 108}, {144, 60, 0}};
  int16_t input[32];
  for (unsigned i = 0; i < 1500; i++) {
    unsigned row = i / 300;
    unsigned count = (unsigned[]){1, 2, 0, 3, 4}[row];
    fw_block b = {{32 * i, 48000, 32}, events, i % 300 ? 0 : count};
    for (unsigned j = 0; j < 32; j++) {
      unsigned t = i * 32 + j;
      int x = (t * 11) % 2400;
      input[j] = ((x < 1200 ? x : 2400 - x) - 600) * 20;
    }
    if (!run266(&p, &v, &b, input, pcm + 32 * i))
      return 0;
    if (!(i % 300)) {
      trace[row][0] = 0;
      trace[row][1] = count;
      trace[row][2] = v.count;
      trace[row][3] = v.gain;
      trace[row][4] = v.steps;
      trace[row][5] = limit.max_steps;
    }
  }
  return trace[0];
}
