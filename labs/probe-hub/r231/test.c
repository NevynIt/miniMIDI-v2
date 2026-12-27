#include "meter.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
  static _Alignas(64) mm_cell cells[5];
  static const uint32_t wave[256] = {
#include "wave.inc"
  };
  mm_arena a;
  meter m;
  meter_level l;
  mm_cell x = {{0}};
  assert(mm_init(&a, cells, 3));
  assert(!meter_init(&m, &a, wave) && a.used == 0);
  assert(mm_init(&a, cells, 5));
  assert(!meter_init(&m, &a, NULL) && a.used == 0);
  assert(meter_init(&m, &a, wave) && a.used == 4);
  cells[4].pcm[0] = 42;
  meter_source s = {0x40000000, 0xffffffff, 1, 32767};
  meter_generate(&s, wave, &x);
  assert(x.pcm[0] == 32767 && s.step == 31 && s.impulse == 0);
  assert(meter_pb(&m, &x, &l) == METER_FILL);
  assert(l.rails == 1 && l.peak == 32767);
  for (unsigned i = 1; i < 4; i++) {
    assert(meter_rr(&m) == METER_FILL && m.index == 0);
    assert(meter_pb(&m, &x, &l) == METER_FILL);
  }
  mm_cell saved[4];
  memcpy(saved, cells, sizeof saved);
  for (unsigned i = 0; i < 520; i++) {
    assert(meter_rr(&m) == (i == 519 ? METER_READY : METER_MORE));
    unsigned bin = m.bin, index = m.index;
    for (unsigned j = 0; j < 32; j++)
      x.pcm[j] = -100 - (int)i;
    assert(meter_pb(&m, &x, &l) == METER_FROZEN);
    assert(l.peak == 100 + i && l.rms == 100 + i && !l.rails);
    assert(!memcmp(saved, cells, sizeof saved) && bin == m.bin &&
           index == m.index);
  }
  assert(meter_rearm(&m));
  assert(meter_pb(&m, &x, &l) == METER_FILL && !memcmp(cells, &x, sizeof x));
  assert(cells[4].pcm[0] == 42);
  puts("PASS short arena, no table, saturation, wrap, 520 interleaved meters, "
       "frozen window, rearm and guard");
}
