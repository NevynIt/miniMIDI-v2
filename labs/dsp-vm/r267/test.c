#include "mixed.h"
#include <assert.h>
#include <stdio.h>
extern int16_t *render(unsigned, unsigned, unsigned);
extern uint16_t *history(void);
int main(void) {
  mix267 m[2] = {{.gain = 256}, {.gain = 96}};
  fw_midi ev[] = {{144, 60, 127}, {0},          {176, 74, 99}, {144, 61, 0},
                  {144, 60, 64},  {128, 60, 0}, {144, 1, 128}, {0}};
  for (unsigned k = 0; k < 8; k++)
    for (unsigned c = 0; c < 2; c++) {
      mix267 *p = m + c;
      fw_midi e = ev[k];
      if (c && k == 0)
        e.b = 33;
      fw_block b = {{32 * k, 48000, 32}, &e, k == 7 ? 2 : !!e.status};
      for (int j = 0; j < 32; j++)
        p->input.pcm[j] = -32768 + 2114 * j;
      assert(fwrite(p, 1, 136, stdout) == 136 &&
             fwrite(&e, 1, 3, stdout) == 3 && fputc(b.count, stdout) != EOF);
      fw_pb pb = mix_pb267;
      assert(pb(p, &b) == (k < 6 ? 32 : 0));
      int v = k < 3 ? (c ? 33 : 127) : k == 4 ? 64 : 0;
      assert(p->velocity == v && p->peak == v * p->gain &&
             p->meter.status == 176 && p->meter.a == 74 &&
             p->meter.b == p->peak / 256);
      for (int j = 0; j < 32; j++)
        assert(p->output.pcm[j] == p->input.pcm[j] * v * p->gain / 32768);
      assert(fwrite(p, 1, 136, stdout) == 136);
    }
  m[0].gain = 257;
  fw_block b = {{0, 48000, 32}, 0, 0};
  assert(!mix_pb267(m, &b));
  for (unsigned a = 0; a < 2; a++)
    for (unsigned t = 0; t < 2; t++) {
      int16_t *p = render(a, 192, t);
      assert(p && fwrite(p, 2, 48000, stdout) == 48000 &&
             fwrite(history(), 8, 1500, stdout) == 1500);
    }
}
