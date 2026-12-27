#include "library.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
unsigned act272(unsigned, unsigned);
unsigned state272(unsigned);
char *query272(void);
int16_t *audio272(void);
static void limits(void) {
  static _Alignas(64) mm_cell cells[AQ_DEPTH];
  static item263 items[CAP263];
  for (unsigned i = 0; i < CAP263; i++)
    items[i] = (item263){.id = i + 1,
                         .program = i,
                         .format = PCM263,
                         .name = "abcdefghijklmnopqrstuvwxyZ12345",
                         .parts = 1};
  library272 u;
  mm_arena a;
  assert(mm_init(&a, cells, 3) && !init272(&u, &a, items, 32, 1));
  assert(mm_init(&a, cells, 4) && init272(&u, &a, items, 32, 1));
  assert(search272(&u, "tuvwxyz12345", 12) == OK272 && u.count == 32);
  assert(page272(&u, 10) == OK272 && row272(&u, 1)->id == 32 && !row272(&u, 2));
  assert(search272(&u, "x", 13) == INVALID272 &&
         page272(&u, 11) == INVALID272 && u.page == 10);
  assert(search272(&u, "!", 1) == OK272 && !row272(&u, 0));
  assert(choose272(&u, 1) == OK272);
  ticket263 t = u.catalog.pending.ticket;
  assert(cancel272(&u, t) == OK272 &&
         supply272(&u, t, 0, items[0].digest, 1) == STALE272);
  assert(choose272(&u, 2) == OK272 &&
         supply272(&u, t, 0, items[0].digest, 1) == STALE272);
  assert(choose272(&u, 33) == MISSING272);
  fprintf(stderr, "limits PASS library=%zu cells=%zu\n", sizeof u,
          sizeof cells);
}
int main(void) {
  limits();
  const unsigned commands[][4] = {{0, 0, 0, 0},
                                  {1, 4, 0, 0},
                                  {3, 101, 0, 0},
                                  {7, 0, WAIT272, 0},
                                  {4, 0, 0, 0},
                                  {4, 0, 0, 0},
                                  {8, 60, 0, 0},
                                  {7, 0, 0, 101},
                                  {1, 0, 0, 101},
                                  {2, 1, 0, 101},
                                  {3, 201, 0, 101},
                                  {4, 0, 0, 101},
                                  {8, 60, UNSUPPORTED272, 101},
                                  {6, 0, 0, 101},
                                  {2, 0, 0, 101},
                                  {3, 102, 0, 101},
                                  {5, 0, MISSING272, 101},
                                  {9, 60, 0, 101},
                                  {3, 102, 0, 101},
                                  {4, 0, 0, 101},
                                  {4, 0, 0, 101},
                                  {4, 0, 0, 101},
                                  {8, 67, 0, 101},
                                  {7, 0, STALE272, 101},
                                  {7, 1, 0, 102},
                                  {3, 103, 0, 102},
                                  {4, 0, 0, 102},
                                  {8, 60, 0, 102},
                                  {6, 0, 0, 102},
                                  {3, 999, MISSING272, 102}};
  FILE *f = fopen("takes.pcm", "wb");
  assert(f);
  strcpy(query272(), "WoOd");
  for (unsigned i = 0; i < sizeof commands / sizeof commands[0]; i++) {
    const unsigned *r = commands[i];
    unsigned result = act272(r[0], r[1]);
    if (result != r[2])
      fprintf(stderr, "unexpected step=%u result=%u\n", i, result);
    assert(result == r[2] && state272(5) == r[3] && state272(7) == r[3]);
    if (i == 1)
      assert(state272(0) == 2 && state272(10) == 102);
    if (i == 9)
      assert(state272(9) == 201 && state272(10) == 202);
    if (!result && (r[0] == 8 || r[0] == 9)) {
      unsigned peak = 0;
      for (unsigned j = 0; j < 24000; j++) {
        int x = audio272()[j];
        if (x < 0)
          x = -x;
        if ((unsigned)x > peak)
          peak = x;
      }
      assert(peak && fwrite(audio272(), 2, 24000, f) == 24000);
      fprintf(stderr, "step=%u id=%u note=%u peak=%u\n", i, state272(8), r[1],
              peak);
    }
    printf("%u,%u,%u", r[0], r[1], result);
    for (unsigned j = 0; j < 12; j++)
      printf(",%u", state272(j));
    puts("");
  }
  fclose(f);
}
