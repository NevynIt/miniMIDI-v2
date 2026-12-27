#include "room.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
extern unsigned replay(void);
extern int16_t window[32];
extern int16_t *render(unsigned, unsigned, unsigned);
extern uint32_t *history(void);
static _Alignas(64) mm_cell mem[CELLS265];
static int16_t ref[192000];
static void impulse(unsigned decay, int variant) {
  mm_arena a;
  room265 r = {.decay = decay};
  assert(mm_init(&a, mem, CELLS265 - 1) && !prepare265(&r, &a) && !a.used);
  assert(mm_init(&a, mem, CELLS265) && prepare265(&r, &a) &&
         a.used == CELLS265);
  fw_pb pb = pb265;
  fw_block b = {{0, 48000, 32}, 0, 0};
  int16_t x[32] = {8192}, z[32] = {16384}, out[32];
  r.out = out;
  r.send[0] = variant ? x : z;
  r.send[1] = variant ? x : 0;
  unsigned long long energy[8] = {0};
  unsigned last = 0;
  for (unsigned i = 0; i < 6000; i++) {
    b.clock.first = i * 32;
    r.mute = variant && i >= 100 && i < 200;
    assert(pb(&r, &b) == 32);
    r.send[0] = r.send[1] = 0;
    for (unsigned j = 0; j < 32; j++) {
      unsigned n = 32 * i + j;
      if (n < 1541)
        assert(!out[j]);
      if (n == 1541)
        assert(out[j] == 1024);
      if (variant)
        assert(out[j] == (r.mute ? 0 : ref[n]));
      else
        ref[n] = out[j];
      if (out[j])
        last = n;
      energy[n / 24000] += (int)out[j] * out[j];
    }
  }
  if (!variant) {
    fprintf(stderr, "feedback %u last nonzero %u energy per half-second", decay,
            last);
    for (int i = 0; i < 8; i++)
      fprintf(stderr, " %llu", energy[i]);
    fputc('\n', stderr);
    assert(energy[0] && energy[7] == 0);
    if (decay)
      assert(energy[1] && energy[0] > energy[1] && energy[1] > energy[2]);
  }
  r.decay = 30001;
  assert(!pb(&r, &b));
}
int main(void) {
  assert(replay() == 32 && window[0] == 1024);
  assert(fwrite(window, 2, 32, stdout) == 32);
  impulse(0, 0);
  impulse(24576, 0);
  impulse(24576, 1);
  impulse(30000, 0);
  for (unsigned mode = 0; mode < 3; mode++)
    for (unsigned mute = 0; mute < 2; mute++) {
      int16_t *p = render(mode, 80, mute);
      uint32_t *h = history();
      assert(p && h[750 * 3] == 0 && h[750 * 3 + 1] == mute && h[1000 * 3 + 2]);
      assert(fwrite(p, 2, 96000, stdout) == 96000 &&
             fwrite(h, 4, 9000, stdout) == 9000);
    }
}
