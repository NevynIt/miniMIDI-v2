#include "delayed.h"
_Alignas(64) static mm_cell pool[AQ_DEPTH];
static aq_queue q;
int rows[32][8];
/* Submit on block 0, observe after one RR turn per block.
   Mode 1 cancels after staging, 2 simulates failed completion. */
int replay(unsigned delay, unsigned mode) {
  if (delay > 24 || mode > 2)
    return -1;
  mm_arena a;
  if (!mm_init(&a, pool, AQ_DEPTH) || !aq_init(&q, &a))
    return -1;
  aq_token t[4], next = {0};
  aq_request r = {7, 1, 128, 64};
  aq_delay w = {.delay = delay, .fail = mode == 2};
  for (int i = 0; i < 4; i++)
    if (aq_submit(&q, r, 0, &t[i]) != AQ_ACCEPTED)
      return -1;
  for (unsigned i = 0; i < delay + 6; i++) {
    bool reused = i >= delay + 4;
    if (i == delay + 3 && mode == 1)
      aq_cancel(&q, t[0]);
    unsigned action = i == 0 ? IDLE : aq_step(&w, &q);
    unsigned submit = aq_submit(&q, r, 0, &next);
    aq_range range;
    unsigned poll = aq_poll(&q, reused ? next : t[0], &range);
    int retirement = -1;
    if (i == delay + 2 || i == delay + 3)
      retirement = aq_retire(&q, t[0]);
    int stale = -1;
    if (i == delay + 4)
      stale = aq_finish(&q, t[0], 64);
    int *v = rows[i];
    v[0] = i * FW_FRAMES;
    v[1] = action;
    v[2] = submit;
    v[3] = poll;
    v[4] = range.length;
    v[5] = retirement;
    v[6] = stale;
    v[7] = reused ? next.generation : t[0].generation;
  }
  return delay + 6;
}
#ifdef HOST
#include <assert.h>
#include <stdio.h>
int main(void) {
  printf("delay,mode,frame,worker,submit,poll,ready_bytes,retire,stale_finish,"
         "generation\n");
  for (int d = 0; d <= 24; d++)
    for (int m = 0; m < 3; m++) {
      int n = replay(d, m);
      assert(n == d + 6);
      for (int i = 0; i < n; i++) {
        int *v = rows[i];
        assert(v[2] == (i == d + 4 ? AQ_ACCEPTED : AQ_BUSY));
        assert(v[3] == (i == d + 3 ? (m == 0   ? AQ_READY
                                      : m == 1 ? AQ_CANCELLED
                                               : AQ_FAILED)
                                   : AQ_BUSY));
        assert(v[4] == (i == d + 3 && !m ? 64 : 0));
        assert(v[5] == (i == d + 2 ? AQ_BUSY : i == d + 3 ? AQ_ACCEPTED : -1));
        assert(v[6] == (i == d + 4 ? AQ_ERROR : -1));
        assert(v[7] == 1 + (i >= d + 4));
        printf("%d,%d", d, m);
        for (int j = 0; j < 8; j++)
          printf(",%d", v[j]);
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
