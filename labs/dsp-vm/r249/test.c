#include "keys.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
extern int16_t *render(unsigned, unsigned, unsigned);
extern uint8_t *history(void);
static bool dummy(void *ctx, const note249 *n, int32_t *sum) {
  unsigned *calls = ctx;
  ++*calls;
  for (unsigned i = 0; i < 32; i++)
    sum[i] += n->tail ? -20000 : 20000;
  return !n->tail;
}
int main(void) {
  int16_t out[32], ref[32];
  fw_midi m[4] = {
      {144, 50, 100}, {144, 57, 90}, {144, 60, 127}, {144, 62, 127}};
  fw_block b = {{0, 48000, 32}, m, 4};
  unsigned calls = 0;
  rack249 r = {.layers = {{dummy, &calls}, {0}}};
  assert(activate249(&r, 1) && !activate249(&r, 3) && r.mask == 1 &&
         !activate249(&r, 4));
  assert(play249(&r, &b, out) == 32 && calls == 4 && out[31] == 32767);
  b.count = 0;
  assert(activate249(&r, 0) && play249(&r, &b, out) == 32 && out[0] == -32768 &&
         !r.used);
  assert(play249(&r, &b, out) == 32 && !out[31]);
  r = (rack249){.layers = {{dummy, &calls}, {dummy, &calls}}};
  assert(activate249(&r, 3));
  b.count = 4;
  calls = 0;
  assert(play249(&r, &b, out) == 32 && r.used == 6 && calls == 6 &&
         r.steals == 2 && r.notes[0].key == 57);
  b.count = 5;
  assert(!play249(&r, &b, out) && calls == 6);
  b.count = 1;
  m[0] = (fw_midi){144, 50, 99};
  assert(play249(&r, &b, out) && r.notes[4].position == 2);
  m[0].status = 128;
  assert(play249(&r, &b, out) && r.used == 6 && r.notes[4].position == 1);
  m[0] = (fw_midi){176, 64, 127};
  m[1] = (fw_midi){128, 50, 0};
  b.count = 2;
  assert(play249(&r, &b, out) && r.used == 6);
  m[0].b = 0;
  m[1] = (fw_midi){144, 67, 80};
  assert(play249(&r, &b, out) && r.used == 6 && r.notes[0].key == 60 &&
         r.notes[4].key == 67);
  p229 p = {0};
  p229_init(&p, (p229_tables){p229_wave, p229_pitch});
  p.output = ref;
  keys249 a = {.tables = p.tables, .colour = 26, .cutoff = 72};
  r = (rack249){.layers = {{fm249, &a}, {dummy, &calls}}};
  assert(activate249(&r, 1));
  b.count = 1;
  m[0] = (fw_midi){144, 61, 120};
  for (int i = 0; i < 80; i++) {
    if (i == 10)
      m[0].status = 128;
    b.count = i == 0 || i == 10;
    b.clock.first = 32 * i;
    assert(p229_pb(&p, &b) == 32 && play249(&r, &b, out) == 32 &&
           !memcmp(ref, out, 64));
  }
  assert(!r.used);
  assert(activate249(&r, 3));
  b.count = 1;
  m[0].status = 144;
  assert(play249(&r, &b, out) && r.used == 2 && out[0] == 20000);
  static _Alignas(64) mm_cell cells[2];
  mm_arena arena;
  mm_track track;
  mm_write w = {0};
  mm_read read = {0};
  assert(mm_init(&arena, cells, 2) && mm_bind(&arena, &track, 2, 0, 0) &&
         mm_writer(&track, &w));
  pb249_state bound = {.rack.layers = {{fm249, &a}},
                       .output = mm_output(&w, 0)};
  fw_pb pb = pb249;
  assert(activate249(&bound.rack, 1) && pb(&bound, &b) == 32);
  mm_publish(&w);
  assert(mm_reader(&track, &read));
  assert(mm_input(&read, 0)[31] != 0);
  mm_release(&read);
  for (unsigned i = 0; i < 3; i++) {
    int16_t *pcm = render(96, i ? 280 : 0, i == 0 ? 0 : i == 1 ? 820 : 1000);
    assert(pcm);
    uint8_t *h = history();
    assert(h[4 * 700] + h[4 * 700 + 1] == 6 && h[4 * 700 + 3] == (i ? 4 : 0));
    if (i == 1)
      assert(h[820 * 4 + 2] == 3 && !h[884 * 4 + 1]);
    for (int j = 1065 * 32; j < 48000; j++)
      assert(!pcm[j]);
    assert(fwrite(pcm, 2, 48000, stdout) == 48000 &&
           fwrite(h, 1, 6000, stdout) == 6000);
  }
}
