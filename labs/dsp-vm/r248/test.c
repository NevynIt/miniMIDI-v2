#include "kit.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
extern void prepare248(kit248 *);
extern int16_t *render(unsigned, unsigned, unsigned);
extern uint32_t *history(void);
static _Alignas(64) mm_cell cells[2];
int main(void) {
  mm_arena a;
  mm_track t;
  mm_write w = {0};
  mm_read read = {0};
  assert(mm_init(&a, cells, 2) && mm_bind(&a, &t, 2, 0, 0) &&
         mm_writer(&t, &w));
  kit248 k = {
      .wave = p229_wave, .trim = {75, 90, 36, 55}, .out = mm_output(&w, 0)};
  prepare248(&k);
  reset248(&k, 19);
  fw_midi m[4] = {
      {153, 36, 127}, {153, 38, 127}, {153, 42, 127}, {153, 46, 127}};
  fw_block b = {{0, 48000, 32}, m, 4};
  fw_pb pb = pb248;
  assert(pb(&k, &b) == 32 && !k.cuts && k.hit[0].step < 13421773);
  for (int i = 0; i < 4; i++)
    assert(k.hit[i].velocity == 127);
  int16_t ref[32], out[32];
  memcpy(ref, k.out, 64);
  mm_publish(&w);
  assert(mm_reader(&t, &read) && !memcmp(ref, mm_input(&read, 0), 64));
  mm_release(&read);
  k.out = out;
  reset248(&k, 19);
  assert(pb(&k, &b) && !memcmp(out, ref, 64));
  reset248(&k, 20);
  assert(pb(&k, &b) && memcmp(out, ref, 64));
  reset248(&k, 19);
  k.choke = 1;
  assert(pb(&k, &b) && k.cuts == 1 && !k.hit[2].velocity && k.hit[3].velocity);
  b.count = 1;
  m[0].a = 44;
  assert(pb(&k, &b) && k.cuts == 2 && !k.hit[3].velocity && k.hit[2].velocity);
  m[0] = (fw_midi){137, 44, 0};
  assert(pb(&k, &b) && k.hit[2].velocity);
  m[0] = (fw_midi){153, 40, 120};
  assert(pb(&k, &b) && k.hit[1].phase == 32 && k.cuts == 3);
  k.snare.bytes = 0;
  assert(pb(&k, &b) && k.misses == 1 && k.cuts == 4 && !k.hit[1].velocity &&
         k.hit[0].velocity);
  prepare248(&k);
  reset248(&k, 0);
  m[0] = (fw_midi){153, 35, 127};
  k.trim[0] = 0;
  assert(pb(&k, &b) && k.hit[0].velocity);
  for (int i = 0; i < 32; i++)
    assert(!out[i]);
  k.trim[0] = 100;
  assert(pb(&k, &b));
  memcpy(ref, out, 64);
  k.trim[0] = 50;
  assert(pb(&k, &b));
  for (int j = 0; j < 32; j++)
    assert(2 * out[j] - ref[j] >= -1 && 2 * out[j] - ref[j] <= 1);
  k.trim[0] = 101;
  assert(!pb(&k, &b));
  k.trim[0] = 75;
  b.count = 5;
  assert(!pb(&k, &b));
  b.count = 1;
  reset248(&k, 9);
  m[0].status = 144;
  assert(pb(&k, &b) && !k.hit[0].velocity);
  m[0] = (fw_midi){153, 36, 0};
  assert(pb(&k, &b) && !k.hit[0].velocity);
  m[0] = (fw_midi){153, 37, 120};
  assert(pb(&k, &b) && !k.hit[0].velocity);
  for (int lane = 0; lane < 4; lane++) {
    m[0] = (fw_midi){153, (uint8_t[]){36, 38, 42, 46}[lane], 127};
    reset248(&k, 7);
    b.count = 1;
    unsigned long long energy = 0;
    int peak = 0;
    for (unsigned j = 0; j < 1025; j++) {
      assert(pb(&k, &b));
      b.count = 0;
      for (int i = 0; i < 32; i++) {
        int x = out[i];
        if (x < 0)
          x = -x;
        if (x > peak)
          peak = x;
        energy += x * x;
      }
    }
    assert(!k.hit[lane].velocity && energy && peak < 32767);
    fprintf(stderr, "lane %d peak %d energy %llu\n", lane, peak, energy);
  }
  for (int i = 0; i < 3; i++) {
    int16_t *pcm = render(i != 0, 55, i == 2 ? 20 : 19);
    uint32_t *h = history();
    assert(pcm && (h[3 * 187] & 8) && !!(h[3 * 188] & 8) == (i == 0));
    assert(fwrite(pcm, 2, 48000, stdout) == 48000 &&
           fwrite(h, 4, 4500, stdout) == 4500);
  }
}
