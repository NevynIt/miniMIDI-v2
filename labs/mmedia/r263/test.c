#include "catalog.h"
#include <assert.h>
#include <stdio.h>
extern unsigned act263(unsigned, unsigned);
extern unsigned state263(unsigned);
static item263 rows[CAP263];
static void limits(void) {
  catalog263 c = {0};
  for (unsigned i = 0; i < CAP263; i++)
    rows[i] = (item263){.id = 100 + i,
                        .name = "test",
                        .bank = 16383,
                        .program = 96 + i,
                        .format = MMI263,
                        .parts = 4};
  assert(mount263(&c, rows, CAP263 + 1, 1) == FULL263);
  assert(mount263(&c, rows, CAP263, 1) == OK263);
  assert(program263(&c, 1, 16383, 127) == OK263 && c.candidate == rows + 31);
  ticket263 t = c.pending.ticket;
  assert(request263(&c, 2, 100) == STALE263);
  assert(program263(&c, 1, 16384, 0) == INVALID263);
  assert(supply263(&c, t, 4, 0, 0) == INVALID263);
  digest263 d = {0};
  for (unsigned i = 4; i; i--) {
    assert(ready263(&c, t) == WAIT263);
    assert(supply263(&c, t, i - 1, &d, i) == OK263);
    assert(supply263(&c, t, i - 1, &d, i) == STALE263);
  }
  assert(commit263(&c, t) == OK263 && c.active.handles[3] == 4 &&
         c.active.ticket.id == 131);
  assert(request263(&c, 1, 100) == OK263);
  ticket263 cancelled = c.pending.ticket;
  assert(cancel263(&c, cancelled) == OK263);
  assert(commit263(&c, cancelled) == STALE263);
  assert(request263(&c, 1, 132) == MISSING263);
  assert(program263(&c, 1, 0, 0) == MISSING263);
  assert(mount263(&c, 0, 0, 1) == STALE263);
  item263 other[2] = {rows[0], rows[0]};
  assert(mount263(&c, other, 2, 2) == INVALID263);
  other[1].id++;
  assert(mount263(&c, other, 2, 2) == INVALID263);
  other[1].program++;
  item263 swap = other[0];
  other[0] = other[1];
  other[1] = swap;
  assert(mount263(&c, other, 2, 2) == OK263);
  assert(request263(&c, 2, 100) == OK263);
  assert(c.candidate == other + 1 && c.active.ticket.id == 131);
  assert(request263(&c, 1, 100) == STALE263 && c.candidate == other + 1);
  ticket263 stale = c.pending.ticket;
  assert(request263(&c, 2, 100) == OK263);
  assert(supply263(&c, stale, 0, &d, 1) == STALE263);
  assert(request263(&c, 2, 999) == MISSING263 && !c.candidate);
  assert(request263(&c, 2, 101) == OK263);
  assert(commit263(&c, c.pending.ticket) == WAIT263);
  assert(mount263(&c, 0, 0, 3) == OK263);
  assert(!c.candidate && c.active.ticket.id == 131);
  assert(stop263(&c, stale) == STALE263 && stop263(&c, t) == OK263);
  assert(mount263(&c, rows, 32, UINT32_MAX) == OK263);
  c.serial = UINT32_MAX;
  assert(request263(&c, UINT32_MAX, 100) == EXHAUSTED263);
  assert(mount263(&c, rows, 32, 1) == STALE263);
}
int main(void) {
  limits();
  fprintf(stderr, "limits PASS item=%zu catalog=%zu binding=%zu\n",
          sizeof(item263), sizeof(catalog263), sizeof(binding263));
  const unsigned script[][4] = {{0, 0, 0, 0},
                                {1, 0, 0, 0},
                                {2, 0, 0, 0},
                                {3, 0, WAIT263, 0},
                                {2, 0, 0, 0},
                                {3, 0, 0, 101},
                                {1, 1, 0, 101},
                                {2, 0, 0, 101},
                                {4, 0, MISSING263, 101},
                                {1, 1, 0, 101},
                                {5, 0, CHANGED263, 101},
                                {1, 2, 0, 101},
                                {7, 0, 0, 101},
                                {6, 0, STALE263, 101},
                                {1, 3, 0, 101},
                                {2, 0, 0, 101},
                                {3, 0, 0, 201},
                                {1, 4, 0, 201},
                                {8, 0, 0, 201},
                                {1, 1, 0, 201},
                                {2, 0, 0, 201},
                                {2, 0, 0, 201},
                                {2, 0, 0, 201},
                                {3, 0, 0, 102},
                                {9, 0, 0, 0}};
  for (unsigned i = 0; i < sizeof script / sizeof script[0]; i++) {
    const unsigned *a = script[i];
    unsigned result = act263(a[0], a[1]);
    assert(result == a[2] && state263(1) == a[3]);
    printf("%u,%u,%u", a[0], a[1], result);
    for (unsigned j = 0; j < 9; j++)
      printf(",%u", state263(j));
    puts("");
  }
}
