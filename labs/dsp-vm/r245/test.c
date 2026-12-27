#include "fm.h"
#include <assert.h>
#include <stdio.h>
extern fm245 fixture;
extern const fw_block block;
extern void setup(unsigned);
extern int16_t *render(unsigned, unsigned, unsigned);
extern uint32_t *history(void);
int main(void) {
  for (unsigned g = 0; g < 3; g++) {
    setup(g);
    fw_block b = block;
    assert(pb245(&fixture, &b) == 32);
    assert(fwrite(fixture.out, 2, 32, stdout) == 32);
    b.count = 0;
    assert(pb245(&fixture, &b) == 32);
    assert(fwrite(fixture.out, 2, 32, stdout) == 32);
    for (int i = 0; i < 4; i++)
      assert(fixture.voice[i].amp == 2048 &&
             fixture.voice[i].phase == p229_pitch[block.events[i].a] * 64u);
    int16_t *x = render(g, 80, 32);
    assert(x && history()[4 * 1112 + 3] == 4 && history()[4 * 1113 + 3] == 0);
    assert(fwrite(x, 2, 48000, stdout) == 48000 &&
           fwrite(history(), 4, 6000, stdout) == 6000);
  }
  setup(3);
  assert(!pb245(&fixture, &block));
  setup(0);
  fw_block b = block;
  b.count = 5;
  assert(!pb245(&fixture, &b));
  fw_midi m = {148, 50, 90};
  b.events = &m;
  b.count = 1;
  assert(!pb245(&fixture, &b));
  m.status = 144;
  fixture.feedback = 0;
  assert(pb245(&fixture, &block));
  uint32_t p = 0;
  for (int i = 0; i < 32; i++)
    p229_osc(&p, p229_pitch[50], p229_wave, 0);
  assert(fixture.voice[0].phase == p);
  b.count = 0;
  fm245 solo = {
      .tables = {p229_wave, p229_pitch}, .out = fixture.out, .depth = 80};
  b.count = 1;
  assert(pb245(&solo, &b));
  b.count = 0;
  assert(pb245(&solo, &b));
  for (int j = 0; j < 32; j++) {
    int16_t sample = p229_osc(&p, p229_pitch[50], p229_wave, 80 * 128);
    assert(solo.out[j] == mm208_mul(sample, (33 + j) * 90));
  }
}
