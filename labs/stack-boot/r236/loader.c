#include "loader.h"
#include <stddef.h>
static int entry(span236 s, uint32_t pc) {
  return (pc & 1) && pc > s.address && pc - s.address < s.size;
}
static void put(instance236 *x, uint32_t word) {
  const plan236 *p = x->plan;
  uint8_t *d = x->ram + (p->section[9].address - p->base);
  __builtin_memcpy(__builtin_assume_aligned(d, 4), &word, 4);
}
result236 prepare236(instance236 *x, const plan236 *p, mm_arena *a,
                     uint32_t target, uint32_t cpu) {
  if (x->phase != EMPTY236)
    return ORDER236;
  if (p->version != 1 || (cpu != 6 && cpu != 8) || p->cpu != cpu ||
      p->context > 1)
    return ABI236;
  if (p->base != target || target % 64 || !p->size || p->size > 1024 ||
      target > UINT32_MAX - p->size)
    return RANGE236;
  const span236 *s = p->section;
  unsigned count = 9 + p->context;
  for (unsigned i = 0; i < count; i++) {
    uint32_t n = s[i].size, b = s[i].address;
    if (!n || b % (i < 3 || i == 4 ? 2 : 4) || b < target || n > p->size ||
        b - target > p->size - n)
      return RANGE236;
    for (unsigned j = 0; j < i; j++)
      if (b < s[j].address + s[j].size && s[j].address < b + n)
        return OVERLAP236;
  }
  if (!entry(s[0], p->init) || !entry(s[0], p->stop) || !entry(s[4], p->pb) ||
      s[5].size != 4 || s[6].size != 140 || s[7].size != 128 ||
      s[8].size != 128 ||
      (p->context ? (s[9].size != 4 || p->bind != s[7].address)
                  : (p->bind || s[9].address || s[9].size)))
    return ABI236;
#ifndef HOST236
  if ((uintptr_t)(a->base + a->used) != target)
    return RANGE236;
#endif
  uint8_t *d = (uint8_t *)mm_reserve(a, (p->size + 63) / 64);
  if (!d)
    return SPACE236;
  x->plan = p;
  x->ram = d;
  for (unsigned i = 0; i < count; i++) {
    unsigned k = s[i].address - target;
    for (unsigned j = 0; j < s[i].size; j++, k++)
      d[k] = i < 5 ? p->bytes[k] : 0;
  }
  if (p->context)
    put(x, p->bind);
  x->phase = BOUND236;
  return OK236;
}
result236 advance236(instance236 *x, phase236 next) {
  if (next < INIT236 || next > STOPPED236 || next != x->phase + 1)
    return ORDER236;
  const plan236 *p = x->plan;
  if (next == INIT236 || next == STOPPED236) {
#ifndef HOST236
    ((void (*)(void *))(uintptr_t)(next == INIT236 ? p->init : p->stop))(
        (void *)(uintptr_t)p->section[6].address);
#endif
  }
  if (next == CONNECTED236 && p->context) {
    const uint8_t *d = x->ram + (p->section[9].address - p->base);
    for (unsigned i = 0; i < 4; i++)
      if (d[i] != (uint8_t)(p->bind >> (8 * i)))
        return ABI236;
  }
  if (next == STOPPED236) {
    for (unsigned i = 7; i <= 8; i++)
      for (unsigned j = 0; j < 128; j++)
        x->ram[p->section[i].address - p->base + j] = 0;
  }
  x->phase = next;
  return OK236;
}
result236 route236(instance236 *x, unsigned sink) {
  if (x->phase != LIVE236)
    return ORDER236;
  if (!x->plan->context || sink > 1)
    return ABI236;
  put(x, x->plan->section[7 + sink].address);
  return OK236;
}
uint32_t run236(instance236 *x, const fw_block *b) {
  if (x->phase != LIVE236 || !b || b->clock.frames != 32)
    return 0;
#ifdef HOST236
  return 0;
#else
  const plan236 *p = x->plan;
  typedef uint32_t (*port)(void *, const fw_block *, uint32_t);
  return ((port)(uintptr_t)p->pb)((void *)(uintptr_t)p->section[6].address, b,
                                  p->section[9].address);
#endif
}
