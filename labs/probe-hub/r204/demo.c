#include "cases.h"
#include "examples/dummy.h"
#define N (sizeof cases / sizeof cases[0])
static const fw_entries entries = {FW_VERSION, dummy_pb, dummy_rr, dummy_call};
static fw_row rows[FW_BLOCK_CAP];
static unsigned used;
/* For case zero only, move the CC between frames 1 and 32. */
unsigned replay(unsigned id, unsigned frame) {
  used = 0;
  if (id >= N || (id == 0 && (frame < 1 || frame > 32)))
    return FW_RANGE;
  fw_fixture f = cases[id];
  if (!id)
    f.input[1].frame = frame;
  dummy_state s = {2};
  unsigned result = fw_run(&entries, &s, &f, rows);
  if (!result)
    used = f.blocks;
  return result;
}
unsigned blocks(void) { return used; }
unsigned field(unsigned i, unsigned col) {
  if (i >= used)
    return 0;
  const fw_row *r = &rows[i];
  switch (col) {
  case 0:
    return (uint32_t)(r->clock.first >> 32);
  case 1:
    return (uint32_t)r->clock.first;
  case 2:
    return r->clock.rate;
  case 3:
    return r->clock.frames;
  case 4:
    return r->count;
  case 5:
    return r->pb;
  case 6:
    return r->call;
  case 7:
    return r->rr;
  default:
    return col < 8 + FW_EVENT_CAP ? r->events[col - 8] : 0;
  }
}
#ifndef __wasm__
#include <stdio.h>
int main(void) {
  puts("case,result,row,first_hi,first_lo,rate,frames,count,pb,call,rr,event0,"
       "event1,event2,event3");
  for (unsigned id = 0; id < N; id++) {
    unsigned code = replay(id, 31);
    for (unsigned i = 0; i < (used ? used : 1); i++) {
      printf("%u,%u,%u", id, code, i);
      for (unsigned k = 0; k < 12; k++)
        printf(",%u", field(i, k));
      puts("");
    }
  }
}
#else
/* Freestanding struct copies on wasm32. */
void *memcpy(void *dst, const void *src, __SIZE_TYPE__ n) {
  for (unsigned i = 0; i < n; i++)
    ((unsigned char *)dst)[i] = ((const unsigned char *)src)[i];
  return dst;
}
#endif
