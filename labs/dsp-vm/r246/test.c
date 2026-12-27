#include "additive.h"
#include <assert.h>
#include <stdio.h>
extern additive246 fixture;
extern const fw_block block;
extern void setup(unsigned);
extern int16_t *render(unsigned, unsigned, unsigned);
extern uint32_t *history(void);
int main(void) {
  for (unsigned g = 0; g < 3; g++) {
    setup(g);
    fw_block b = block;
    for (unsigned j = 0; j < 2; j++) {
      assert(pb246(&fixture, &b) == 32);
      assert(fwrite(fixture.out, 2, 32, stdout) == 32);
      b.count = 0;
    }
    for (int i = 0; i < 4; i++)
      assert(fixture.voice[i].count == 8 &&
             fixture.voice[i].phase == p229_pitch[block.events[i].a] * 64u);
    int16_t *pcm = render(g, 8, 66);
    assert(pcm && history()[750 * 4 + 2] == 32 && !history()[1313 * 4 + 3]);
    assert(fwrite(pcm, 2, 48000, stdout) == 48000 &&
           fwrite(history(), 4, 6000, stdout) == 6000);
  }
  setup(3);
  assert(!pb246(&fixture, &block));
  setup(0);
  fixture.partials = 9;
  assert(!pb246(&fixture, &block));
  fixture.partials = 0;
  assert(!pb246(&fixture, &block));
  setup(0);
  fw_block b = block;
  b.count = 5;
  assert(!pb246(&fixture, &b));
  fw_midi m = {144, 127, 127};
  b.events = &m;
  b.count = 1;
  assert(pb246(&fixture, &b) && fixture.voice[0].count == 1);
  FILE *fp = fopen("out/spectrum.pcm", "wb");
  assert(fp);
  for (unsigned g = 0; g < 3; g++)
    for (unsigned div = 0; div < 2; div++) {
      uint32_t pitch[128] = {0};
      pitch[60] = 1u << (25 - div);
      additive246 s = {.tables = {p229_wave, pitch},
                       .out = fixture.out,
                       .profile = g,
                       .partials = 8};
      m.a = 60;
      b.count = 1;
      for (unsigned i = 0; i < 10; i++) {
        assert(pb246(&s, &b) == 32);
        b.count = 0;
        if (i >= 2)
          assert(fwrite(s.out, 2, 32, fp) == 32);
      }
      assert(s.voice[0].phase == 320u * pitch[60]);
    }
  assert(!fclose(fp));
}
