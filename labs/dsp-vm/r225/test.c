#include "transform.h"
#include <assert.h>
#include <stdio.h>
extern uint8_t *render(unsigned, unsigned, unsigned, unsigned);
int main(void) {
  static _Alignas(64) mm_cell cells[1];
  mm_arena arena;
  assert(mm_init(&arena, cells, 1));
  fw_block b = {{0, 48000, 32}, 0, 0};
  fw_pb pb = pb225;
  mc_window a = {b.clock, 2, {{3, {144, 61, 100}}, {3, {176, 1, 32}}}},
            c = {b.clock, 1, {{3, {144, 61, 90}}}};
  transform225 t = {.rule = {0xab5, 0, {4, 7}, 60, 2, 1, 74, 1},
                    .control = mm_reserve(&arena, 1)};
  mc_link link = {0};
  mc_session session = {1, 1};
  mc_reset(&link, session);
  mc_window rx, tx;
  assert(mc_put_midi(&link, session, MC_RX, &a) == MC_OK &&
         mc_get_midi(&link, session, MC_RX, &rx) == MC_OK);
  t.in[0] = &rx;
  t.in[1] = &c;
  assert(pb(&t, &b) == 32 && t.control->pcm[0] == 95);
  assert(mc_put_midi(&link, session, MC_TX, &t.out[1]) == MC_OK &&
         mc_get_midi(&link, session, MC_TX, &tx) == MC_OK);
  assert(tx.count == 7 && t.out[0].count == 1);
  for (unsigned i = 0; i < 7; i++)
    printf("%u %u %u %u\n", tx.event[i].cable, tx.event[i].data.status,
           tx.event[i].data.a, tx.event[i].data.b);
  t.rule.split = 128;
  t.rule.extra = 0;
  t.rule.transpose = 12;
  t.control->pcm[0] = 41;
  t.in[0] = 0;
  c.event[0].data.b = 0;
  assert(pb(&t, &b) && t.out[1].count == 3 && t.out[1].event[2].data.a == 67 &&
         t.state[t.current].notes[0].input == 0 && t.control->pcm[0] == 41);
  t.in[1] = 0;
  t.detach = 1;
  assert(pb(&t, &b) && !t.detach && !t.state[t.current].used);
  t.in[0] = &a;
  a.count = 16;
  t.rule.extra = 2;
  for (unsigned i = 0; i < 16; i++)
    a.event[i] = (mc_event){0, {144, 60, 90}};
  assert(!pb(&t, &b) && t.result == FULL225 && !t.state[t.current].used &&
         !t.out[0].count);
  for (unsigned i = 0; i < 4; i++) {
    a.count = 4;
    assert(pb(&t, &b) && t.out[0].count == 12);
  }
  assert(!pb(&t, &b) && t.result == NOTES225);
  t.in[0] = 0;
  t.detach = 1;
  for (unsigned i = 0; i < 4; i++)
    assert(pb(&t, &b) && t.out[0].count == (i == 3 ? 3 : 15));
  assert(!t.detach && !t.state[t.current].used);
  t.in[0] = &a;
  t.in[1] = &c;
  a.count = c.count = 16;
  t.rule.extra = 0;
  t.rule.transpose = 0;
  t.rule.split = 60;
  for (int i = 0; i < 16; i++) {
    a.event[i] = (mc_event){0, {i % 2 ? 128 : 144, 50, 100}};
    c.event[i] = (mc_event){0, {i % 2 ? 128 : 144, 65, 100}};
  }
  assert(pb(&t, &b) && t.out[0].count == 16 && t.out[1].count == 16);
  a.count = 17;
  assert(!pb(&t, &b) && t.result == INVALID225);
  a.count = 2;
  c.count = 0;
  a.event[0] = (mc_event){0, {176, 64, 127}};
  a.event[1] = (mc_event){0, {248, 0, 0}};
  assert(pb(&t, &b) && t.state[t.current].pedal == 127 &&
         t.out[1].event[1].data.status == 248);
  // Overrun after a mapped CC must not publish the new persistent value.
  t.in[1] = 0;
  a.count = 7;
  t.rule.extra = 2;
  a.event[0] = (mc_event){1, {176, 1, 1}};
  for (unsigned j = 1; j < 7; j++)
    a.event[j] = (mc_event){1, {144, 66, 100}};
  assert(!pb(&t, &b) && t.result == FULL225 && t.control->pcm[0] == 41 &&
         !t.out[1].count);
  // Same source and key retrigger across a split edit, then release FIFO.
  a.count = 1;
  a.event[0] = (mc_event){1, {144, 66, 100}};
  assert(pb(&t, &b));
  t.rule.split = 70;
  t.rule.extra = 0;
  assert(pb(&t, &b));
  a.event[0].data.status = 128;
  assert(pb(&t, &b) && t.out[1].count == 3 && !t.out[0].count);
  assert(pb(&t, &b) && t.out[0].count == 1 && !t.out[1].count);
  assert(pb(&t, &b) && !t.out[0].count && !t.out[1].count);
  for (unsigned i = 0; i < 3; i++) {
    uint8_t *r = render(61, 12, i, 60);
    assert(r);
    for (int j = 0; j < 4; j++)
      for (int k = 1; k <= r[j * 165]; k++) {
        uint8_t *p = r + j * 165 + k * 5;
        printf("%d %d %d %d %d %d %d\n", i, j, p[0], p[1], p[2], p[3], p[4]);
      }
  }
}
