#include "storage238.h"
_Alignas(64) static mm_cell pool[4];
static st_store store;
static unsigned char media[4096], span[2048];
int rows[110][7];
/* 0 read, 1 drain, 2 detach during transfer, 3 injected fault, 4 copy */
int replay(unsigned delay, unsigned mode) {
  if (delay > 60 || mode > 4)
    return -1;
  mm_arena a;
  if (!mm_init(&a, pool, 4) || !st_init(&store, &a) ||
      !st_mount(&store, mode == 4 ? ST_FLASH : ST_PSRAM, media, sizeof media,
                mode == 1))
    return -1;
  for (unsigned i = 0; i < 2048; i++) {
    unsigned char x = (unsigned char)(13 + i * 17);
    media[509 + i] = mode == 1 ? 0 : x;
    span[i] = mode == 1 ? x : 0;
  }
  store.delay = delay;
  aq_token token, barrier;
  st_op op = mode == 1 ? ST_STREAM_OUT : mode == 4 ? ST_COPY : ST_STREAM_IN;
  if (st_submit(&store, op, 509, span, 2048, 2048, &token) != AQ_ACCEPTED)
    return -1;
  if (mode == 1 && st_flush(&store, &barrier) != AQ_ACCEPTED)
    return -1;
  int finished = 0;
  for (unsigned i = 0; i < 110; i++) {
    if (i == delay + 9 && mode == 2)
      st_remove(&store);
    if (i == delay + 9 && mode == 3)
      store.fail_next = true;
    unsigned action = st_step(&store);
    aq_range r;
    unsigned status = st_poll(&store, token, &r);
    int drain = -1;
    if (mode == 1) {
      aq_range f;
      drain = st_poll(&store, barrier, &f);
      if (status == AQ_READY)
        store.delay = 0;
    }
    int *v = rows[i];
    v[0] = i * 32;
    v[1] = action;
    v[2] = finished ? 2048 : store.moved;
    v[3] = status;
    v[4] = r.length;
    v[5] = drain;
    v[6] = r.data ? r.data[2047] : -1;
    if (status == AQ_READY) {
      finished = 1;
      if (r.length != 2048 || r.offset != 509)
        return -1;
      for (unsigned j = 0; j < 2048; j++)
        if (r.data[j] != (unsigned char)(13 + j * 17) ||
            media[509 + j] != r.data[j])
          return -1;
    } else if (r.data || r.length)
      return -1;
    if (status != AQ_BUSY && drain != AQ_BUSY) {
      if (st_retire(&store, token) != AQ_ACCEPTED)
        return -1;
      if (mode == 1 && st_retire(&store, barrier) != AQ_ACCEPTED)
        return -1;
      return i + 1;
    }
  }
  return -1;
}
#ifdef HOST
#include <assert.h>
#include <stdio.h>
int main(void) {
  int delays[] = {0, 9, 12, 17, 60};
  puts("delay,mode,frame,action,staged,status,ready,flush,last_byte");
  for (int k = 0; k < 5; k++)
    for (int m = 0; m < 5; m++) {
      int d = delays[k], n = replay(d, m);
      int fail = m == 2 || m == 3;
      assert(n == d + (fail ? 10 : m == 1 ? 36 : 34));
      for (int i = 0; i < n; i++) {
        int *r = rows[i];
        assert(r[3] == (fail && i == n - 1 ? AQ_FAILED
                        : i >= d + 33      ? AQ_READY
                                           : AQ_BUSY));
        assert(r[4] == (i >= d + 33 ? 2048 : 0));
        assert(r[5] == (m == 1 ? (i == n - 1 ? AQ_READY : AQ_BUSY) : -1));
        printf("%d,%d", d, m);
        for (int j = 0; j < 7; j++)
          printf(",%d", r[j]);
        puts("");
      }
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
