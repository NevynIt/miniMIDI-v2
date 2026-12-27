#include "history.h"
#include <assert.h>
#include <stdio.h>
extern p07_history history;
extern p07_take take;
int replay(unsigned);
static void edges(void) {
  _Alignas(64) static mm_cell cells[P07_CELLS];
  mm_arena a;
  assert(mm_init(&a, cells, 31) && !p07_init(&history, &a));
  assert(mm_init(&a, cells, 32) && p07_init(&history, &a));
  frame_source src;
  p05_state song;
  uint64_t base = UINT64_C(1) << 32;
  assert(frame_start(&src, 2, base, 44100) && !p05_init(&song, &src.next));
  /* 1/32 at 300 bpm = 1102.5 frames. Start inside a block. */
  unsigned total = 0;
  for (unsigned f = 0; f <= 8832; f += 32) {
    frame_tick t;
    p05_view v;
    p05_event e[] = {{300000, 7, P05_TEMPO}, {288, 7, P05_METER}, {0, 7, P05_START}};
    if (f == 8800) e[0] = (p05_event){0, 27, P05_STOP};
    assert(frame_next(&src, &t) && !p05_block(&song, &t, e, !f ? 3 : f == 8800, &v));
    p07_input in[16] = {0};
    unsigned n = 0;
    if (!f) {
      in[0].offset = 32;
      assert(p07_capture(&history, &v, in, 17) == P07_BAD);
      assert(p07_capture(&history, &v, in, 1) == P07_BAD);
      p07_input chord[] = {
          {6, {1, 145, 60, 30}}, {6, {0, 145, 60, 40}}, {6, {0, 145, 60, 80}}, {7, {0, 145, 60, 0}}};
      assert(!p07_capture(&history, &v, chord, 4));
      assert(history.live.count == 2 && history.live.keys[0].midi.source == 1 &&
             history.live.keys[1].midi.b == 80);
      assert(p07_capture(&history, &v, 0, 0) == P07_BAD);
      total++;
      continue;
    }
    while (total < 128 && n < 16) {
      in[n++] = (p07_input){1, {0, 176, 1, total}};
      total++;
    }
    if (f == 8832) {
      assert(!p07_keep(&history, &take) && take.count == 128 && take.start == base + 7);
      for (unsigned i = 0; i < 9; i++)
        assert(take.bar[i] == (2205 * i + 1) / 2);
      in[n++] = (p07_input){0, {0, 144, 99, 70}};
    }
    assert(!p07_capture(&history, &v, in, n));
  }
  assert(p07_keep(&history, &take) == P07_LOST && take.rows[127].midi.b == 127);
}
int main(void) {
  edges();
  fprintf(stderr, "history %zu + ring %zu take %zu\n", sizeof history, P07_CELLS * sizeof(mm_cell),
          sizeof take);
  for (unsigned mode = 0; mode < 5; mode++) {
    int n = replay(mode);
    assert(n == ((int[]){68, 68, -2, -1, -3})[mode]);
    if (mode >= 2) {
      assert(take.count == 68 && take.bar[8] == 714240);
      continue;
    }
    assert(history.written == 174 && take.start == 92160 && take.epoch == 244 && take.rate == 48000);
    assert(take.opening.count == 2 && take.opening.keys[0].sustained &&
           take.opening.keys[0].frame == 91660 && take.opening.keys[1].frame == 92158);
    assert(take.opening.pedal[0] == 1 && take.opening.program[0][0] == 13);
    assert(history.live.count == 1 && history.live.keys[0].midi.a == 60);
    for (unsigned i = 0; i <= 8; i++)
      assert(take.bar[i] == 92160 * i - (mode && i > 4 ? (i - 4) * 5760 : 0));
    puts("frame,id,source,status,a,b");
    /* Memory sink drains actual 32-frame replay windows in stable order. */
    unsigned i = 0;
    for (unsigned f = 0; f < take.bar[8]; f += FW_FRAMES) {
      while (i < take.count && take.rows[i].frame < f + FW_FRAMES) {
        p07_row r = take.rows[i];
        printf("%u,%u,%u,%u,%u,%u\n", (unsigned)r.frame, i + 1, r.midi.source, r.midi.status, r.midi.a,
               r.midi.b);
        assert(r.frame >= f);
        i++;
      }
    }
    assert(i == 68);
    take.rows[0].midi.a = 63;
    assert(!p07_keep(&history, &take) && take.rows[0].midi.a == 62);
  }
}
