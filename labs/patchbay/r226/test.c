#include "mix.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
  _Alignas(64) mm_cell cells[32];
  mm_arena arena;
  mm_track tracks[20];
  mm_write w[20] = {0};
  mm_read r[16] = {0};
  assert(mm_init(&arena, cells, 32));
  p03_mix m = {.inputs = 16, .outputs = 4};
  for (unsigned i = 0; i < 20; i++) {
    assert(mm_bind(&arena, &tracks[i], 1, 0, 9));
    assert(mm_writer(&tracks[i], &w[i]));
    int16_t *ptr = mm_output(&w[i], 0);
    if (i >= 16) {
      m.output[i - 16] = ptr;
      continue;
    }
    for (unsigned f = 0; f < 32; f++)
      ptr[f] = (f & 1) ? -32768 : 32767;
    mm_publish(&w[i]);
    assert(mm_reader(&tracks[i], &r[i]));
    m.input[i] = mm_input(&r[i], 0);
    for (unsigned o = 0; o < 4; o++)
      m.current[o][i] = m.target[o][i] = o == 0   ? 32768
                                         : o == 1 ? -32768
                                         : o == 2 ? (i < 8 ? 32768 : -32768)
                                                  : 2048;
  }
  fw_pb pb = p03_pb;
  fw_block b = {{288, 48000, 32}, 0, 0};
  assert(!pb(&m, &b));
  for (unsigned f = 0; f < 32; f++) {
    assert(m.output[0][f] == (f & 1 ? -32768 : 32767));
    assert(m.output[1][f] == (f & 1 ? 32767 : -32768));
    assert(!m.output[2][f]);
    assert(m.output[3][f] == (f & 1 ? -32768 : 32767));
  }
  assert(m.clips[0] == 32 && m.clips[1] == 32 && m.clips[2] == 0 &&
         m.clips[3] == 16);
  assert(m.peak[0] == 32768 && m.peak[2] == 0);
  for (unsigned i = 0; i < 16; i++)
    mm_release(&r[i]);
  for (unsigned i = 16; i < 20; i++)
    mm_publish(&w[i]);
  printf("PASS R207 16 x 4, cancellation after eight hot lanes, clips "
         "32/32/0/16, full negative peak 32768\n");

  // Two independently phased 12 and 6 kHz square tones, 48 kHz.
  int16_t x[32], y[32], l[32], h[32];
  m = (p03_mix){.inputs = 2, .outputs = 2, .input = {x, y}, .output = {l, h}};
  for (int i = 0; i < 32; i++) {
    x[i] = i % 4 < 2 ? 8192 : -8192;
    y[i] = i % 8 < 4 ? 4096 : -4096;
  }
  m.target[0][0] = m.current[0][0] = 24576;
  m.target[0][1] = m.current[0][1] = 8192;
  m.target[1][0] = m.current[1][0] = 32768;
  assert(!pb(&m, &b));
  for (int i = 0; i < 32; i++)
    assert(l[i] == 3 * x[i] / 4 + y[i] / 4 && h[i] == x[i]);
  assert(m.peak[0] == 7168 && m.peak[1] == 8192);
  m.target[1][0] = 0;
  assert(!pb(&m, &b));
  for (int i = 0; i < 32; i++)
    assert(h[i] == x[i] * (31 - i) / 32);
  m.muted = 3;
  m.target[1][0] = 16384;
  assert(!pb(&m, &b));
  assert(!m.peak[0] && !m.peak[1] && m.pre[0] == 8192 && m.pre[1] == 4096 &&
         m.current[1][0] == 16384);
  m.muted = 0;
  assert(!pb(&m, &b));
  for (int i = 0; i < 32; i++)
    assert(h[i] == x[i] / 2);
  int32_t pair[2];
  for (int i = 0; i <= 127; i++) {
    assert(!p03_pan(32768, i, pair));
    assert(pair[0] == (i <= 64 ? 32768 : (32768 * (127 - i) + 31) / 63));
    assert(pair[1] == (i >= 64 ? 32768 : 512 * i));
  }
  assert(p03_pan(32768, 128, pair) == P03_GAIN);
  assert(p03_ramp(-32768, 32768, 31) == 32768);
  assert(p03_ramp(32768, -32768, 0) == 30720);
  m.target[1][1] = 32769;
  p03_mix saved = m;
  int16_t before[32];
  memcpy(before, h, sizeof h);
  assert(pb(&m, &b) == P03_GAIN && !memcmp(h, before, sizeof h) &&
         !memcmp(&saved, &m, sizeof m));
  m.inputs = 17;
  assert(pb(&m, &b) == P03_LAYOUT);
  m.inputs = 2;
  m.outputs = 5;
  assert(pb(&m, &b) == P03_LAYOUT);
  m.outputs = 2;
  m.output[0] = x;
  assert(pb(&m, &b) == P03_LAYOUT);
  b.clock.frames = 31;
  assert(pb(&m, &b) == P03_CLOCK);
  printf("PASS two known tones 7168/8192, 32-frame ramp, mute advances, "
         "wet/dry, pan 128 positions, refusals, host state %zu bytes\n",
         sizeof m);
}
