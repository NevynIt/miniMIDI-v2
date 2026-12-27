#include "vfs264.h"
_Alignas(64) static mm_cell cells[4];
static st_store store;
static vf_volume catalog;
static unsigned char media[256], bytes[128];
int rows[80][8];
/* 0 commit, 1 failed barrier, 2 removal, 3 cancellation */
int replay(unsigned delay, unsigned mode) {
  if (delay > 30 || mode > 3)
    return -1;
  mm_arena a;
  vf_volume *v = &catalog;
  vf_handle old, w, reader;
  vf_ticket t;
  for (unsigned i = 0; i < 128; i++) {
    media[i] = 17;
    media[128 + i] = 0;
    bytes[i] = 93;
  }
  if (!mm_init(&a, cells, 4) || !st_init(&store, &a) ||
      !st_mount(&store, ST_SRAM, media, 256, true) || !vf_init(v, &store) ||
      !vf_define(v, "Song/Keys", 0, 128, 128, true, 0) ||
      vf_open(v, "Song/Keys", 0, &old) != VF_OK ||
      vf_open(v, "Song/Keys", 128, &w) != VF_OK ||
      vf_write(v, w, 0, bytes, 128, 128, &t) != VF_ACCEPTED)
    return -1;
  vf_handle expired;
  if (vf_open(v, "Song/Keys", 0, &expired) != VF_OK ||
      vf_close(v, expired) != VF_OK)
    return -1;
  store.delay = delay;
  unsigned stage = 0;
  for (unsigned i = 0; i < 80; i++) {
    if (i == delay + 2) {
      if (mode == 2)
        st_remove(&store);
      if (mode == 3 && vf_cancel(v, t) != VF_OK)
        return -1;
    }
    unsigned action = st_step(&store);
    aq_range result;
    unsigned status = vf_collect(v, t, &result);
    vf_extent original, current;
    vf_status view = vf_stat(v, old, &original);
    vf_status stale;
    if (vf_open(v, "Song/Keys", 0, &reader) == VF_OK) {
      stale = vf_close(v, expired);
      expired = reader;
      if (vf_stat(v, reader, &current) != VF_OK || vf_close(v, reader) != VF_OK)
        return -1;
    } else {
      stale = vf_close(v, expired);
      current = (vf_extent){0};
    }
    int *r = rows[i];
    r[0] = i * 32;
    r[1] = stage;
    r[2] = action;
    r[3] = status;
    r[4] = original.revision;
    r[5] = current.revision;
    r[6] = result.length;
    r[7] = stale;
    if (view == VF_OK && original.offset != 0)
      return -1;
    if (status == VF_BUSY)
      continue;
    if (stage == 0 && status == VF_READY) {
      if (result.length != 128 || vf_replace(v, w, &t) != VF_ACCEPTED)
        return -1;
      stage = 1;
      store.fail_next = mode == 1;
      continue;
    }
    if (vf_close(v, w) != VF_OK || vf_close(v, old) != VF_OK)
      return -1;
    for (unsigned j = 0; j < 128; j++)
      if (media[j] != 17 || (!mode && media[128 + j] != 93))
        return -1;
    return i + 1;
  }
  return -1;
}
#ifdef HOST
#include <assert.h>
#include <stdio.h>
int main(void) {
  puts("delay,mode,frame,operation,worker,status,original,new_open,bytes,stale_"
       "close");
  for (unsigned d = 0; d <= 30; d++)
    for (unsigned m = 0; m < 4; m++) {
      int n = replay(d, m);
      assert(n == (int)(m < 2 ? 6 + 2 * d : 3 + d));
      for (int i = 0; i < n; i++) {
        int *r = rows[i];
        int last = i == n - 1;
        assert(r[3] == (last              ? (m == 0   ? VF_READY
                                             : m == 1 ? VF_FAILED
                                             : m == 2 ? VF_OFFLINE
                                                      : VF_CANCELLED)
                        : i == (int)d + 3 ? VF_READY
                                          : VF_BUSY));
        assert(r[4] == (last && m == 2 ? 0 : 1) &&
               r[5] == (last && m == 0 ? 2 : r[4]));
        assert(r[6] == (i == (int)d + 3 ? 128 : 0) && r[7] == VF_STALE);
        printf("%u,%u", d, m);
        for (int j = 0; j < 8; j++)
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
