#include "synth.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
extern int16_t *render(unsigned, unsigned, unsigned);
extern uint8_t *active(void);
static _Alignas(64) mm_cell cells[2];
int main(void) {
  extern int fixture229(p229 *, int16_t *);
  p229 fixture;
  int16_t window[32];
  assert(fixture229(&fixture, window));
  mm_arena arena;
  assert(mm_init(&arena, cells, 2));
  p229 p = {0};
  p229_init(&p, (p229_tables){p229_wave, p229_pitch});
  mm_track track;
  assert(mm_bind(&arena, &track, 2, 0, 0));
  mm_write w = {0};
  assert(mm_writer(&track, &w));
  p.output = mm_output(&w, 0);
  fw_midi m[5] = {
      {144, 60, 127}, {144, 62, 127}, {144, 64, 127}, {144, 65, 127}};
  fw_block b = {{0, 48000, 32}, m, 4};
  assert(p229_pb(&p, &b) == 32);
  int16_t expected[32];
  memcpy(expected, p.output, 64);
  mm_publish(&w);
  mm_read reader = {0};
  assert(mm_reader(&track, &reader));
  assert(!memcmp(expected, mm_input(&reader, 0), 64));
  mm_release(&reader);
  int16_t guarded[34] = {123};
  guarded[33] = 321;
  p.output = guarded + 1;
  m[0].a = 67;
  m[1].a = 69;
  b.count = 2;
  assert(p229_pb(&p, &b) == 32);
  for (int i = 0; i < 6; i++)
    assert(p.state.voices[i].velocity == 127);
  p229 before;
  memcpy(&before, &p, sizeof p);
  int16_t untouched[34];
  memcpy(untouched, guarded, sizeof guarded);
  b.count = 5;
  assert(!p229_pb(&p, &b));
  b.count = 2;
  m[1].a = 128;
  assert(!p229_pb(&p, &b));
  m[1].a = 69;
  b.clock.frames = 31;
  assert(!p229_pb(&p, &b));
  b.clock.frames = 32;
  assert(!memcmp(&before, &p, sizeof p) &&
         !memcmp(untouched, guarded, sizeof guarded));
  m[0].a = 60;
  b.count = 1;
  assert(p229_pb(&p, &b) == 32 && p.state.voices[0].position == 2);
  m[0].status = 128;
  assert(p229_pb(&p, &b) == 32 && !p.state.voices[0].tail);
  m[0] = (fw_midi){176, 64, 127};
  m[1] = (fw_midi){144, 60, 0};
  b.count = 2;
  assert(p229_pb(&p, &b) == 32 && !p.state.voices[0].tail);
  m[0].b = 0;
  b.count = 1;
  assert(p229_pb(&p, &b) == 32 && p.state.voices[0].tail);
  m[0] = (fw_midi){144, 127, 1};
  assert(p229_pb(&p, &b) == 32 && p.state.voices[0].key == 127);
  p229_panic(&p);
  b.count = 0;
  assert(p229_pb(&p, &b) == 32);
  for (int i = 1; i <= 32; i++)
    assert(!guarded[i]);
  assert(guarded[0] == 123 && guarded[33] == 321);
  assert(p229_env(2047, 1) == 2048 && p229_env(1, 0) == 0 &&
         p229_env(0, 0) == 0);
  assert(p229_pole(-32768, 32767, 32767) == 32765);
  assert(p229_pole(32767, -32768, 65535) == -32766);
  uint32_t phase = UINT32_MAX;
  assert(!p229_osc(&phase, 1, p229_wave, 0) && !phase);
  for (unsigned n = 1; n <= 6; n++) {
    int16_t *pcm = render(36, 80, n);
    assert(active()[500] == n && !active()[1065]);
    for (int i = 1065 * 32; i < 48000; i++)
      assert(!pcm[i]);
    assert(fwrite(pcm, 2, 48000, stdout) == 48000);
  }
  fprintf(stderr, "state %zu voice %zu window/steal/FIFO/pedal/Panic passed\n",
          sizeof(p.state), sizeof(p229_voice));
}
