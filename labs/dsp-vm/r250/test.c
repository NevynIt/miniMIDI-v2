#include "delay.h"
#include <assert.h>
#include <stdio.h>
extern delay250 fixture;
extern const fw_block block;
extern int16_t *render(unsigned, unsigned, unsigned);
extern uint32_t *history(void);
static _Alignas(64) mm_cell cells[512];
static mm_arena arena;
static int16_t x[32], y[32];
static delay250 init(unsigned n, uint32_t base) {
  assert(mm_init(&arena, cells, 512));
  delay250 d = {
      .input = x, .output = y, .wet = 32768, .taps = {base, 0, 0, ECHO250}};
  assert(bind250(&d, &arena, n));
  for (int i = 0; i < 32; i++)
    x[i] = 0;
  return d;
}
int main(void) {
  fw_pb pb = pb250;
  assert(pb(&fixture, &block) == 32 && fixture.head == 24);
  assert(fwrite(fixture.output, 2, 32, stdout) == 32);
  delay250 d = init(512, 16384u << 16);
  d.feedback = 16384;
  x[0] = 16384;
  for (unsigned n = 0; n < 8193; n++) {
    assert(pb(&d, &block) == 32);
    for (unsigned i = 0; i < 32; i++) {
      int expected = !i && n && !(n % 512) ? 16384 >> (n / 512 - 1) : 0;
      assert(y[i] == expected);
    }
    x[0] = 0;
  }
  assert(!bind250(&d, &arena, 513) && !bind250(&d, &arena, 3));
  d.taps.base++;
  assert(!pb(&d, &block) && d.head == 32);
  d = init(1, 31 * 65536 + 32768);
  x[0] = 16000;
  assert(pb(&d, &block) && y[31] == 8000);
  x[0] = 0;
  assert(pb(&d, &block) && y[0] == 8000);
  d = init(1, 65536);
  d.feedback = -16384;
  x[0] = 16384;
  assert(pb(&d, &block) && !y[0] && y[1] == 16384 && y[2] == -8192 && !y[16]);
  d = init(2, 32 * 65536);
  for (int i = 0; i < 32; i++)
    x[i] = 16000;
  assert(pb(&d, &block));
  d.taps.base = 64 * 65536;
  for (int i = 0; i < 32; i++)
    x[i] = 0;
  assert(pb(&d, &block));
  for (int i = 0; i < 32; i++)
    assert(y[i] == 16000 - (i + 1) * 500);
  assert(pb(&d, &block) && y[0] == 16000);
  d = init(1, 65536);
  d.wet = 0;
  x[0] = 32767;
  assert(pb(&d, &block) && y[0] == 32767);
  d.taps.depth = 32;
  assert(!pb(&d, &block));
  d.taps.depth = 0;
  d.feedback = 32001;
  assert(!pb(&d, &block));
  d = init(1, 2 * 65536);
  d.taps.mode = CHORUS250;
  d.taps.depth = 4;
  x[0] = 16000;
  assert(pb(&d, &block) && y[2] == 8000 && y[6] == 8000);
  d = init(1, 2 * 65536);
  d.taps.mode = FLANGE250;
  d.taps.depth = 4;
  d.phase = 1u << 30;
  x[0] = 16000;
  assert(pb(&d, &block) && y[4] == 16000 && !y[2] && !y[6]);
  for (unsigned mode = 0; mode < 3; mode++)
    for (unsigned shift = 0; shift < 2; shift++) {
      int16_t *p = render(mode, 60, shift);
      unsigned base = (unsigned[]){7200, 590, 10}[mode];
      assert(p && history()[600 * 3 + 2] == base * (1 + shift));
      assert(fwrite(p, 2, 48000, stdout) == 48000 &&
             fwrite(history(), 4, 4500, stdout) == 4500);
    }
}
