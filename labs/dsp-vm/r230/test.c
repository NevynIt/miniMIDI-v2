#include "pcm.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
extern int16_t *render(unsigned, unsigned, unsigned);
extern uint32_t *history(void);
static void formats(void) {
  uint8_t p[5] = {91, 0, 0, 0, 93};
  for (int x = -32768; x <= 32767; x++) {
    for (unsigned w = 2; w <= 3; w++) {
      pack230(p + 1, w, x);
      assert(p[0] == 91 && p[4] == 93 && p[w] == (uint8_t)((uint16_t)x >> 8) &&
             p[w - 1] == (uint8_t)x);
      assert(unpack230(p + 1, w) == x);
    }
    assert(!p[1]);
    p[1] = 127;
    assert(unpack230(p + 1, 3) == x);
    p[1] = 128;
    assert(unpack230(p + 1, 3) == (x == 32767 ? x : x + 1));
  }
  for (int f = 0; f < 65536; f++) {
    int rise = (int)(((int64_t)65535 * f + 32768) / 65536);
    int fall = (int)(((int64_t)65535 * f + 32767) / 65536);
    assert(linear230(-32768, 32767, f) == -32768 + rise);
    assert(linear230(32767, -32768, f) == 32767 - fall);
  }
}
int main(void) {
  formats();
  assert(ratio230(44100, 48000, 65536) == 60211 &&
         ratio230(48000, 48000, 131072) == 131072);
  assert(!ratio230(0, 48000, 65536) && !ratio230(1, 0, 1) &&
         !ratio230(1, 1, 16383) && !ratio230(1, 1, 262145));
  assert(ratio230(1, 1, 16384) == 16384 && ratio230(1, 1, 262144) == 262144);
  static _Alignas(64) mm_cell cells[2];
  mm_arena arena;
  mm_track t;
  mm_write w = {0};
  mm_read read = {0};
  assert(mm_init(&arena, cells, 2) && mm_bind(&arena, &t, 2, 0, 0) &&
         mm_writer(&t, &w));
  fw_block b = {{0, 48000, 32}, 0, 0};
  fw_pb pb = pb230;
  uint8_t pcm[260 * 2];
  for (int i = 0; i < 260; i++)
    pack230(pcm + 2 * i, 2, i * 100 - 10000);
  stream230 s = {{pcm, sizeof pcm, 260, 2, 1, 0},
                 0,
                 65535,
                 262144,
                 0,
                 0,
                 mm_output(&w, 0)};
  assert(pb(&s, &b) == 32 && s.pos == 128 && s.frac == 65535);
  mm_publish(&w);
  assert(mm_reader(&t, &read) && mm_input(&read, 0)[31] == 2500);
  mm_release(&read);
  int16_t out[32];
  s.out = out;
  for (unsigned step = 16384; step <= 262144; step += 1) {
    s.pos = 0;
    s.frac = 65535;
    s.step = step;
    for (unsigned block = 0; block < 2; block++) {
      assert(pb(&s, &b) == 32);
      for (unsigned j = 0; j < 32; j++) {
        uint32_t phase = 65535 + (block * 32 + j) * step;
        assert(out[j] == (int)((phase * 100u + 32768u) / 65536u) - 10000);
      }
      unsigned end = 65535 + (block + 1) * 32 * step;
      assert(s.pos == end / 65536 && s.frac == end % 65536);
    }
  }
  s = (stream230){{pcm, 6, 3, 2, 1, 0}, 2, 32768, 65536, 1, 3, out};
  assert(pb(&s, &b) && out[0] == -9850 && out[31] == -9850 && s.pos == 2);
  s.loop_start = 2;
  s.step = 262144;
  assert(pb(&s, &b) && out[31] == -9800 && s.pos == 2);
  s.loop_start = s.loop_end = 0;
  assert(pb(&s, &b) && out[0] == -9800 && out[1] == 0 && s.pos == 3 && !s.frac);
  s.src.bytes = 5;
  out[0] = 42;
  assert(!pb(&s, &b) && out[0] == 42 && s.pos == 3);
  s.src.bytes = 6;
  s.loop_start = s.loop_end = 3;
  assert(!pb(&s, &b));
  s.loop_start = s.loop_end = 0;
  s.step = 262145;
  assert(!pb(&s, &b));
  uint8_t stereo[] = {0, 0, 128, 255, 255, 127};
  s = (stream230){{stereo, 6, 1, 3, 2, 0}, 0, 0, 65536, 0, 1, out};
  assert(pb(&s, &b) && out[0] == -32768);
  s.src.select = 1;
  assert(pb(&s, &b) && out[0] == 32767);
  s.src.select = 2;
  assert(pb(&s, &b) && out[0] == 0);
  const unsigned rates[] = {24000, 32000, 48000};
  for (unsigned i = 0; i < 3; i++) {
    int16_t *a = render(32768u << i, i, rates[i]);
    assert(a && fwrite(a, 2, 48000, stdout) == 48000 &&
           fwrite(history(), 4, 3000, stdout) == 3000);
  }
}
