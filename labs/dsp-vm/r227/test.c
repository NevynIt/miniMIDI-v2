#include "mod.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
extern const uint32_t wave227[256];
extern int stub227(int16_t, int *);
extern int16_t *render(unsigned, unsigned, unsigned, unsigned, unsigned);
extern int16_t *values(void);
extern uint32_t *history(void);
static _Alignas(64) mm_cell cells[2];
int main(void) {
  mm_arena arena;
  mm_track track;
  mm_write w = {0};
  mm_read read = {0};
  assert(mm_init(&arena, cells, 2) && mm_bind(&arena, &track, 2, 0, 0) &&
         mm_writer(&track, &w));
  fw_block b = {{0, 48000, 32}, 0, 0};
  fw_pb pb = pb227;
  mod227 m = {.cfg = {1u << 30, 1u << 31, 32767, 0, 1024, 512, 65535, 2000,
                      3000, SINE227, 0, 0},
              .wave = wave227,
              .output = mm_output(&w, 0)};
  assert(pb(&m, &b) == 32 && !m.state.phase);
  mm_publish(&w);
  assert(mm_reader(&track, &read));
  const int16_t *s = mm_input(&read, 0);
  assert(!s[0] && s[1] == 29490 && !s[2] && s[3] == -29490);
  mm_release(&read);
  int16_t out[32], input[32] = {-32768, -32768, -32768, 0, 0, 0};
  m.output = out;
  m.cfg.source = PULSE227;
  reset227(&m, 0);
  assert(pb(&m, &b) && out[0] == 32766 && out[1] == 32766 && !out[2] &&
         !out[3]);
  m.cfg.source = ENV227;
  reset227(&m, 0);
  assert(pb(&m, &b) && out[0] == 1024 && out[1] == 2048 && out[2] == 1536 &&
         out[3] == 1024);
  m.cfg.source = FOLLOW227;
  m.input = input;
  reset227(&m, UINT32_MAX);
  assert(pb(&m, &b) && out[2] == 3072 && out[3] == 2560 && !out[31] &&
         !m.state.gate);
  m.cfg.source = INPUT227;
  m.cfg.step = 0;
  for (unsigned j = 0; j < 32; j++)
    input[j] = 3000;
  assert(pb(&m, &b) && m.state.gate);
  for (unsigned j = 0; j < 32; j++)
    input[j] = 2100;
  assert(pb(&m, &b) && m.state.gate);
  input[31] = 2000;
  assert(pb(&m, &b) && !m.state.gate);
  m.cfg.step = 0x80000001u;
  out[0] = 42;
  assert(!pb(&m, &b) && out[0] == 42 && m.state.phase == UINT32_MAX);
  m.cfg.step = 0;
  m.cfg.slew = 0;
  assert(!pb(&m, &b));
  m.cfg.slew = 1;
  m.cfg.low = m.cfg.high;
  assert(!pb(&m, &b));
  assert(curve227(-16384) == -8192 && curve227(16384) == 8192);
  assert(slew227(-32768, 32767, 65535, 1) == 32767 &&
         slew227(1, -2, 1, 1) == 0);
  int last = -1;
  assert(stub227(-1, &last) == 0 && stub227(0, &last) == -1 &&
         stub227(32767, &last) == 127 && stub227(16384, &last) == 64);
  for (unsigned mode = 0; mode < 4; mode++) {
    m.cfg = (config227){0x12345678, 1u << 31, 22000, 0,    1024, 512,
                        40,         2000,     3000,  mode, 0,    1};
    int16_t audio[32], held[32];
    reset227(&m, 987);
    m.output = audio;
    mod227 h = m;
    h.output = held;
    h.cfg.hold = 1;
    for (unsigned i = 0; i < 64; i++) {
      assert(pb(&m, &b) && pb(&h, &b));
      assert(m.state.phase == 987u + (i + 1) * 32u * m.cfg.step &&
             m.state.phase == h.state.phase && m.state.level == h.state.level &&
             m.state.last == h.state.last);
      for (int j = 0; j < 32; j++)
        assert(held[j] == audio[0]);
    }
    reset227(&m, 987);
    assert(m.state.phase == 987 && !m.state.level && !m.state.last &&
           !m.state.gate);
    for (unsigned rate = 0; rate < 2; rate++) {
      int16_t *pcm = render(mode, 5, rate, 1, 40);
      assert(pcm && fwrite(pcm, 2, 48000, stdout) == 48000 &&
             fwrite(values(), 2, 48000, stdout) == 48000 &&
             fwrite(history(), 4, 4500, stdout) == 4500);
    }
  }
}
