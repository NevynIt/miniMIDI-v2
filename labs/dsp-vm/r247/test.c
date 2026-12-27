#include "fixture.h"
#include <assert.h>
#include <stdio.h>
extern int16_t *render(unsigned, unsigned, unsigned);
extern uint32_t *history(void);
static unsigned active(player247 *p) {
  unsigned n = 0;
  for (int i = 0; i < 6; i++)
    n += !!p->voices[i].velocity;
  return n;
}
int main(void) {
  fixture247 f = {0};
  assert(load247(&f));
  zone247 z = f.zones[0].zone;
  prepared247 tmp;
  z.pcm.bytes--;
  assert(!prepare247(&tmp, &z));
  z.pcm.bytes++;
  z.end++;
  assert(!prepare247(&tmp, &z));
  z.end--;
  z.low = 44;
  assert(!prepare247(&tmp, &z));
  z.low = 45;
  z.hz = 96000;
  assert(!prepare247(&tmp, &z));
  static _Alignas(64) mm_cell cells[2];
  mm_arena arena;
  mm_track track;
  mm_write w = {0};
  mm_read read = {0};
  assert(mm_init(&arena, cells, 2) && mm_bind(&arena, &track, 2, 0, 0) &&
         mm_writer(&track, &w));
  int16_t out[32];
  fw_midi m[4] = {{144, 69, 89}, {144, 81, 90}, {144, 57, 89}, {144, 94, 100}};
  fw_block b = {{0, 48000, 32}, m, 4};
  player247 p = {
      .zones = f.zones, .count = 4, .ready = 15, .out = mm_output(&w, 0)};
  fw_pb pb = pb247;
  assert(pb(&p, &b) == 32 && active(&p) == 4);
  assert(p.voices[0].pos == 32 && p.voices[1].pos == 64 &&
         p.voices[2].zone == 1 && p.voices[3].pos == 16);
  mm_publish(&w);
  assert(mm_reader(&track, &read) && mm_input(&read, 0)[5] != 0);
  mm_release(&read);
  p.out = out;
  b.count = 0;
  for (unsigned i = 1; i < 38; i++)
    assert(pb(&p, &b) == 32);
  assert(p.voices[0].pos == 16);
  b.count = 2;
  m[0] = (fw_midi){192, 10, 0};
  m[1] = (fw_midi){144, 69, 10};
  assert(pb(&p, &b) && p.voices[4].zone == 2 && p.voices[0].zone == 0);
  m[0] = (fw_midi){176, 64, 127};
  m[1] = (fw_midi){128, 69, 0};
  assert(pb(&p, &b) && !p.voices[0].tail && p.voices[4].rank == 1);
  m[0].b = 0;
  b.count = 1;
  assert(pb(&p, &b) && p.voices[0].tail && !p.voices[4].tail);
  m[0] = (fw_midi){144, 69, 127};
  m[1] = m[2] = m[3] = m[0];
  b.count = 4;
  assert(pb(&p, &b) && active(&p) == 6 && p.steals == 3 &&
         p.voices[0].zone == 2);
  b.count = 5;
  assert(!pb(&p, &b) && p.steals == 3);
  p = (player247){
      .zones = f.zones, .count = 4, .ready = 15, .out = out, .channel = 9};
  m[0] = (fw_midi){153, 36, 90};
  b.count = 1;
  assert(pb(&p, &b) && active(&p) == 1);
  b.count = 0;
  for (int i = 1; i < 38; i++)
    assert(pb(&p, &b));
  assert(!active(&p) && !out[31]);
  p = (player247){.zones = f.zones, .count = 4, .ready = 15, .out = out};
  m[0] = (fw_midi){176, 32, 1};
  m[1] = (fw_midi){192, 0, 0};
  m[2] = (fw_midi){144, 69, 127};
  b.count = 3;
  assert(pb(&p, &b) && !active(&p) && p.bank == 1);
  prepared247 dense[8];
  for (unsigned j = 0; j < 8; j++)
    dense[j] = f.zones[0];
  p = (player247){.zones = dense, .count = 8, .ready = 255, .out = out};
  b.count = 4;
  for (unsigned j = 0; j < 4; j++)
    m[j] = (fw_midi){144, 69, 100};
  assert(pb(&p, &b) && active(&p) == 6 && p.steals == 26);
  p.ready = 0;
  b.count = 0;
  assert(pb(&p, &b) && !active(&p) && p.misses == 6 && !out[31]);
  p.ready = 1;
  assert(pb(&p, &b) && !active(&p));
  b.count = 1;
  assert(pb(&p, &b) && active(&p) == 1 && p.misses == 13);
  p.count = 9;
  assert(!pb(&p, &b));
  for (unsigned i = 0; i < 4; i++) {
    int16_t *pcm = render(69, i == 3 ? 89 : 100, i % 3);
    uint32_t *h = history();
    assert(pcm && h[599 * 4] == 3 &&
           h[599 * 4 + 1] == (i == 0 || i == 2 ? 3 : 0));
    assert(h[600 * 4 + 1] == (i ? 0 : 3) &&
           h[600 * 4 + 3] == (i == 1 || i == 2 ? 3 : 0));
    assert(h[1176 * 4] == 3 && !h[1177 * 4]);
    for (unsigned j = 1178 * 32; j < 48000; j++)
      assert(!pcm[j]);
    assert(fwrite(pcm, 2, 48000, stdout) == 48000 &&
           fwrite(h, 4, 6000, stdout) == 6000);
  }
}
