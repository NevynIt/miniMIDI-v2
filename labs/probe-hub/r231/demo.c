#include "meter.h"
static const uint32_t wave[256] = {
#include "wave.inc"
};
static _Alignas(64) mm_cell storage[4];
static meter m;
static meter_source s;
static meter_level level;
static mm_cell cell;
static unsigned test;
unsigned start(unsigned id) {
  mm_arena a;
  if (id > 5 || !mm_init(&a, storage, 4) || !meter_init(&m, &a, wave))
    return 0;
  test = id;
  s.phase = 0;
  s.impulse = id == 0 ? 32767 : 0;
  s.step = id == 1 ? 0x02000000u : id == 2 ? 0x10000000u : 0;
  s.delta = id == 1 ? 0x00200000u : 0;
  return 1;
}
unsigned block(void) {
  meter_generate(&s, wave, &cell);
  if (test == 3 || test == 5)
    for (unsigned i = 0; i < 32; i++)
      cell.pcm[i] = (test == 3 && (i & 1)) ? 32767 : -32768;
  return meter_pb(&m, &cell, &level);
}
unsigned work(void) { return meter_rr(&m); }
unsigned readout(unsigned i) {
  switch (i) {
  case 0:
    return level.peak;
  case 1:
    return level.rms;
  case 2:
    return level.rails;
  case 3:
    return m.blocks;
  case 4:
    return m.bin;
  case 5:
    return m.index;
  default:
    return 0;
  }
}
int sample(unsigned i) {
  return i < m.blocks * 32 ? m.window[i / 32].pcm[i % 32] : 0;
}
unsigned power(unsigned i) { return i < m.bin ? m.power[i] : 0; }
#ifdef NATIVE
#include <assert.h>
#include <stdio.h>
int main(void) {
  assert(!start(6));
  for (unsigned t = 0; t < 6; t++) {
    assert(start(t));
    for (unsigned k = 0; k < 4; k++) {
      assert(work() == METER_FILL);
      assert(block() == METER_FILL);
      printf("%u,%u,%u,%u,%u", t, k, readout(0), readout(1), readout(2));
      for (unsigned i = 0; i < 32; i++)
        printf(",%d", sample(k * 32 + i));
      puts("");
    }
    for (unsigned i = 0; i < 520; i++) {
      assert(!meter_rearm(&m));
      assert(work() == (i == 519 ? METER_READY : METER_MORE));
      assert(m.bin * 128 + m.index == (i + 1) * 16);
      assert(block() == METER_FROZEN);
    }
    assert(work() == METER_READY);
    printf("%u,4", t);
    for (unsigned i = 0; i < 65; i++)
      printf(",%u", power(i));
    puts("");
    assert(meter_rearm(&m) && !meter_rearm(&m) && work() == METER_FILL);
  }
  fprintf(stderr, "meter=%zu source=%zu level=%zu\n", sizeof m, sizeof s,
          sizeof level);
}
#endif
