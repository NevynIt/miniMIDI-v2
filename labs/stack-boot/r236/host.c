#include "loader.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(int argc, char **argv) {
  (void)argc;
  plan236 p;
  FILE *f = fopen(argv[1], "rb");
  assert(f && fread(&p, sizeof p, 1, f) == 1);
  fclose(f);
  _Alignas(64) mm_cell mem[13];
  memset(mem, 0xa7, sizeof mem);
  mm_arena a;
  instance236 x = {0};
  assert(mm_init(&a, mem, 12));
  assert(prepare236(&x, &p, &a, p.base, p.cpu) == SPACE236);
  assert(mm_init(&a, mem, 13));
  assert(prepare236(&x, &p, &a, p.base, 14 - p.cpu) == ABI236);
  span236 save = p.section[6];
  p.section[6].address = p.base;
  assert(prepare236(&x, &p, &a, p.base, p.cpu) == OVERLAP236);
  p.section[6] = save;
  assert(!a.used && ((unsigned char *)mem)[0] == 0xa7);
  assert(!prepare236(&x, &p, &a, p.base, p.cpu));
  assert(advance236(&x, LIVE236) == ORDER236);
  for (int i = INIT236; i <= STOPPED236; i++)
    assert(!advance236(&x, i));
}
