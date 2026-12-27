#include "stream269.h"
_Alignas(64) static mm_cell pool[4];
static st_store store;
static p24 stream;
static unsigned char media[512 * 64], ring[P24_MAX * 64], block[64];
int rows[512][7];
static unsigned char sample(unsigned i, unsigned k) {
  return (unsigned char)(1 + i * 29 + k * 3);
}
int replay(unsigned capacity, unsigned gap, unsigned defer, unsigned mode) {
  if (capacity < 32 || capacity > 256 || gap > 120 || defer > 48 || mode > 2)
    return -1;
  mm_arena a;
  bool w = mode == 1;
  unsigned turns = mode == 2 ? 1 : 2;
  if (!mm_init(&a, pool, 4) || !st_init(&store, &a) ||
      !st_mount(&store, ST_PSRAM, media, sizeof media, w))
    return -1;
  for (unsigned i = 0; i < 512; i++)
    for (unsigned k = 0; k < 64; k++)
      media[i * 64 + k] = w ? 0 : sample(i, k);
  p24 *s = &stream;
  if (!p24_open(s, &store, ring, capacity * 64, 0, 512, w ? 1 : capacity - 16,
                w ? 16 : capacity, w, false))
    return -1;
  for (int n = 0; s->state == P24_PRIME && n < 400; n++)
    p24_service(s);
  if (!p24_arm(s, 0))
    return -1;
  store.delay = gap * turns;
  unsigned pos = 0;
  for (unsigned i = 0; i < 512; i++) {
    if (w)
      for (unsigned k = 0; k < 64; k++)
        block[k] = sample(i, k);
    bool hit = p24_block(s, i * 32, block);
    if (!w) {
      for (unsigned k = 0; k < 64; k++)
        if (block[k] != (hit ? sample(pos, k) : 0))
          return -1;
      pos += hit;
    }
    unsigned grants = i >= 16 + gap && i < 16 + gap + defer ? 0 : turns;
    for (unsigned j = 0; j < grants; j++)
      p24_service(s);
    if (store.active)
      store.delay = 0;
    int *v = rows[i];
    v[0] = i * 32;
    v[1] = s->used;
    v[2] = s->pending;
    v[3] = s->position;
    v[4] = s->misses;
    v[5] = grants;
    v[6] = s->state;
    if (s->used > capacity)
      return -1;
  }
  for (unsigned i = 0; i < 600 && s->pending; i++)
    p24_service(s);
  if (w && !s->misses) {
    for (int i = 0; i < 600 && s->state != P24_DONE; i++)
      p24_service(s);
    if (s->state != P24_DONE || !s->flush)
      return -1;
    for (unsigned i = 0; i < 512; i++)
      for (unsigned k = 0; k < 64; k++)
        if (media[i * 64 + k] != sample(i, k))
          return -1;
  } else if (w && s->state != P24_ERROR)
    return -1;
  if (!w && pos + s->misses != 512)
    return -1;
  return (int)s->misses;
}
#ifdef HOST
#include <assert.h>
#include <stdio.h>
int main(void) {
  puts("mode,stall_blocks,deferred,capacity_blocks,misses,trace_hash");
  unsigned gaps[] = {0,  1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12,
                     13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25,
                     26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38,
                     39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51,
                     52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 90, 120};
  unsigned defers[] = {0, 8, 32};
  for (int m = 0; m < 3; m++)
    for (unsigned i = 0; i < sizeof gaps / sizeof *gaps; i++)
      for (unsigned j = 0; j < 3; j++)
        for (int c = 32; c <= 256; c += 16) {
          int misses = replay(c, gaps[i], defers[j], m);
          assert(misses >= 0);
          unsigned hash = 2166136261u;
          for (int n = 0; n < 512; n++)
            for (int k = 0; k < 7; k++)
              hash = (hash ^ rows[n][k]) * 16777619u;
          printf("%d,%u,%u,%d,%d,%u\n", m, gaps[i], defers[j], c, misses, hash);
        }
}
#endif
#ifdef __wasm__
void *memset(void *p, int c, __SIZE_TYPE__ n) {
  unsigned char *d = p;
  while (n--)
    *d++ = (unsigned char)c;
  return p;
}
#endif
