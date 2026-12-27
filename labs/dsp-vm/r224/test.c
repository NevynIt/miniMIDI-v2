#include "values.h"
#include <assert.h>
#include <stdio.h>
extern int32_t *render(unsigned, unsigned, unsigned, unsigned);
static _Alignas(64) mm_cell mem[2];
int main(void) {
  mm_arena arena;
  bank224 a, b;
  assert(mm_init(&arena, mem, 2));
  spec224 specs[32];
  write224 w[32], r;
  for (int i = 0; i < 32; i++) {
    specs[i] = (spec224){"depth", 0, 127, 0, CC224, MIDI224};
    w[i] = (write224){i, CC224, MIDI224, 127 - i};
  }
  specs[0] = (spec224){"gate", 0, 1, 0, BOOL224, GATE224};
  w[0] = (write224){0, BOOL224, GATE224, 1};
  specs[1] = (spec224){"pitch", -12, 12, 0, INT224, SEMITONE224};
  w[1] = (write224){1, INT224, SEMITONE224, -12};
  assert(init224(&a, &arena, specs, 33, 1) == INVALID224 && !arena.used);
  assert(!init224(&a, &arena, specs, 32, 1) &&
         !init224(&b, &arena, specs, 32, 1));
  assert(init224(&a, &arena, specs, 32, 1) == EXHAUSTED224);
  stamp224 t = {0, 0, 1};
  assert(set224(&a, t, w, 33) == INVALID224 &&
         set224(&a, t, w, 0) == INVALID224);
  w[31].unit = MS224;
  assert(set224(&a, t, w, 32) == TYPE224);
  w[31].unit = MIDI224;
  w[31].value = 128;
  assert(set224(&a, t, w, 32) == RANGE224);
  assert(!a.cell->pcm[0] && a.revision == 1);
  w[31].value = 0;
  assert(!set224(&a, t, w, 32) && a.revision == 2);
  assert(set224(&a, t, w, 1) == ORDER224);
  for (unsigned i = 0; i < 32; i++)
    assert(!get224(&a, i, &r) && r.value == w[i].value && r.type == w[i].type &&
           r.unit == w[i].unit);
  assert(get224(&a, 32, &r) == INVALID224);
  snapshot224 s;
  assert(!snapshot_get224(&a, &s));
  t.frame = 1;
  w[0] = w[1];
  w[1].value = 12;
  assert(!set224(&a, t, w, 2) && a.cell->pcm[1] == 12 && s.values[1] == -12);
  s.schema = 2;
  assert(receive224(&b, t, &s) == INVALID224);
  s.schema = 1;
  s.values[31] = -1;
  assert(receive224(&b, t, &s) == RANGE224 && !b.cell->pcm[0]);
  s.values[31] = 0;
  assert(!receive224(&b, t, &s) && b.cell->pcm[1] == -12);
  t.order++;
  assert(receive224(&b, t, &s) == STALE224);
  t.frame = 0;
  assert(set224(&a, t, w, 1) == ORDER224);
  a.revision = UINT32_MAX;
  assert(set224(&a, t, w, 1) == EXHAUSTED224);
  for (int order = 0; order < 2; order++)
    for (int partial = 0; partial < 2; partial++) {
      int32_t *data = render(112, 32, order, partial);
      assert(data);
      for (int i = 0; i < 5; i++) {
        for (int j = 0; j < 6; j++)
          printf("%d%c", data[i * 6 + j], j == 5 ? '\n' : ' ');
      }
    }
}
