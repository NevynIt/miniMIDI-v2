#include "manager.h"
#include "plans.inc"
static manager255 m;
static installed255 list[3];
static sched_trace trace;
static uint64_t ticks;
static uint64_t timer(void *unused) {
  (void)unused;
  return ++ticks;
}
#ifdef HOST236
_Alignas(64) static mm_cell mem[13];
#else
#define mem ((mm_cell *)0x20001000)
#endif
unsigned step(unsigned op, unsigned id, unsigned epoch, unsigned frame) {
  if (!m.cfg.catalog) {
    for (unsigned i = 0; i < 3; i++)
      list[i] = (installed255){i + 1, plans + i};
    m.cfg = (config255){list, 3, 8, 0x20001000, 13, mem, timer, 0};
  }
  frame_tick t = {epoch, {frame, 48000, 32}};
  if (op != 6)
    return command_255(&m, op, id, &t);
  fw_midi e = {frame == 64 ? 128 : 144, 60, 90};
  return dispatch255(&m, &t, &e, frame % 64 == 0, &trace) ? OK255 : STALE255;
}
unsigned field(unsigned k) {
  switch (k) {
  case 0:
    return m.image.phase;
  case 1:
    return m.loaded;
  case 2:
    return m.pending ? m.pending->id : 0;
  case 3:
    return m.epoch;
  case 4:
    return m.sched.lane[0].next;
  case 5:
    return trace.word[0];
  default:
    return sizeof m;
  }
}
#ifdef NATIVE
#include <stdio.h>
int main(void) {
  unsigned op, id, e, f;
  while (scanf("%u%u%u%u", &op, &id, &e, &f) == 4) {
    printf("%u", step(op, id, e, f));
    for (unsigned i = 0; i < 5; i++)
      printf(",%u", field(i));
    puts("");
  }
}
#endif
