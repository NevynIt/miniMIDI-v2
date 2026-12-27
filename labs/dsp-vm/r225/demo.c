#include "transform.h"
// Four successive gestures. The release intentionally uses a different rule.
static uint8_t rows[4][33][5];
uint8_t *render(unsigned key, unsigned shift, unsigned extra, unsigned split) {
  if (key > 127 || shift > 24 || extra > 2 || split > 128)
    return 0;
  transform225 t = {
      .rule = {0xab5, (int)shift - 12, {4, 7}, split, extra, 1, 74, 1}};
  mc_window a = {0}, b = {0};
  t.in[0] = &a;
  t.in[1] = &b;
  for (unsigned i = 0; i < 4; i++) {
    fw_block block = {{i * 12000, 48000, 32}, 0, 0};
    a.clock = b.clock = block.clock;
    a.count = b.count = 1;
    a.event[0] = (mc_event){0, {144, key, 96}};
    b.event[0] = (mc_event){1, {176, 1, 39}};
    if (i == 1) {
      a.count = 0;
      b.event[0] = (mc_event){1, {145, 48, 88}};
    }
    if (i == 2) {
      t.rule.transpose = 0;
      t.rule.extra = 0;
      t.rule.split = 0;
      a.event[0].data.b = 0;
      b.count = 0;
    }
    if (i == 3) {
      a.count = 0;
      b.event[0] = (mc_event){1, {129, 48, 54}};
    }
    if (!pb225(&t, &block))
      return 0;
    unsigned n = 0;
    for (unsigned d = 0; d < 2; d++)
      for (unsigned j = 0; j < t.out[d].count; j++) {
        mc_event e = t.out[d].event[j];
        uint8_t *r = rows[i][++n];
        r[0] = d;
        r[1] = e.cable;
        r[2] = e.data.status;
        r[3] = e.data.a;
        r[4] = e.data.b;
      }
    rows[i][0][0] = n;
  }
  return rows[0][0];
}
