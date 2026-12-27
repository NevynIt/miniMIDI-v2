#include "history.h"
#include <stddef.h>
#ifdef __wasm__
void *memcpy(void *d, const void *s, size_t n) {
  for (size_t i = 0; i < n; i++)
    ((char *)d)[i] = ((const char *)s)[i];
  return d;
}
void *memset(void *d, int v, size_t n) {
  for (size_t i = 0; i < n; i++)
    ((char *)d)[i] = v;
  return d;
}
#endif
static const struct {
  unsigned frame;
  p07_midi midi;
} score[] = {
#include "build/rows.inc"
};
_Alignas(64) static mm_cell cells[P07_CELLS];
p07_history history;
p07_take take;
int field(unsigned i, unsigned col) {
  if (col == 5 && i <= 8) return take.bar[i];
  if (col == 6) return take.opening.count;
  if (col == 7) return take.opening.keys[0].sustained;
  if (col == 8) return take.opening.program[0][0] - 1;
  if (i >= take.count) return -1;
  p07_row r = take.rows[i];
  switch (col) {
  case 0:
    return r.frame;
  case 1:
    return r.midi.source;
  case 2:
    return r.midi.status;
  case 3:
    return r.midi.a;
  case 4:
    return r.midi.b;
  default:
    return -1;
  }
}
enum { B = 92160 };
static unsigned at(unsigned f, unsigned mode) {
  return mode == 1 && f >= 4 * B ? 5 * B + (f - 4 * B) * 15 / 16 : B + f;
}
int replay(unsigned mode) {
  mm_arena a;
  frame_source src;
  p05_state song;
  if (!mm_init(&a, cells, P07_CELLS) || !p07_init(&history, &a) || !frame_start(&src, 244, 0, 48000) ||
      p05_init(&song, &src.next))
    return -10;
  unsigned j = 0, end = mode == 3 ? 7 * B : at(8 * B, mode);
  for (unsigned f = 0; f <= end; f += 32) {
    frame_tick t;
    p05_view v;
    p05_event e[2] = {{125000, 0, P05_TEMPO}, {0, 0, P05_START}};
    unsigned n = f ? 0 : 2;
    if (mode == 1 && f == 5 * B) {
      e[0].value = 100000;
      e[1] = (p05_event){3 * 256 + 4, 0, P05_METER};
      n = 2;
    }
    if (!frame_next(&src, &t) || p05_block(&song, &t, e, n, &v)) return -11;
    p07_input in[16];
    unsigned m = 0;
#define PUT(time, s, k, x, y)                                                                          \
  do {                                                                                                 \
    unsigned u = (time);                                                                               \
    if (u - f < 32) in[m++] = (p07_input){u - f, {s, k, x, y}};                                        \
  } while (0)
    if (f < B) {
      for (unsigned i = 0; i < 100; i++)
        PUT(401 + 701 * i, 0, 176, 1, i);
      if (mode == 4 && f < 64)
        for (unsigned i = 0; i < (f ? 1u : 16u); i++)
          PUT(f, 2, 144, i, 100);
      PUT(B - 900, 0, 192, 12, 0);
      PUT(B - 800, 0, 176, 64, 127);
      PUT(B - 500, 0, 144, 57, 78);
      PUT(B - 120, 0, 128, 57, 0);
      PUT(B - 2, 0, 144, 62, 93);
    } else {
      if (mode == 2 && f >= B + 256 && f < B + 256 + 320)
        for (unsigned i = 0; i < 16; i++)
          PUT(f, 0, 176, 1, i);
      while (j < sizeof score / sizeof score[0] && at(score[j].frame, mode) < f + 32) {
        in[m++] = (p07_input){at(score[j].frame, mode) - f, score[j].midi};
        j++;
      }
      PUT(at(8 * B, mode), 1, 128, 67, 0);
    }
    if (p07_capture(&history, &v, in, m)) return -12;
  }
  int rc = p07_keep(&history, &take);
  return rc ? -rc : (int)take.count;
}
