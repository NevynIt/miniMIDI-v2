#include "delayed.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
_Alignas(64) static mm_cell pool[6];
static aq_queue q;
int main(void) {
  mm_arena a;
  assert(mm_init(&a, pool + 1, 3) && !aq_init(&q, &a) && !a.used);
  assert(mm_init(&a, pool + 1, 4) && aq_init(&q, &a) && a.used == 4);
  aq_range r;
  aq_job j;
  aq_token t[4], bad = {4, 1};
  aq_request req = {1, 42, 21, 64};
  assert(aq_poll(&q, bad, &r) == AQ_ERROR && !r.data);
  assert(aq_take(&q, &j) == AQ_BUSY);
  for (unsigned i = 0; i < 4; i++) {
    aq_request x = req;
    if (!i)
      x.session = 0;
    if (i == 1)
      x.offset = UINT32_MAX - 63;
    if (i == 2)
      x.length = 0;
    if (i == 3)
      x.length = 65;
    assert(aq_submit(&q, x, NULL, &bad) == AQ_ERROR && bad.slot == 4);
  }
  unsigned char src[64];
  memset(src, 123, 64);
  for (unsigned i = 0; i < 4; i++)
    assert(aq_submit(&q, req, src, &t[i]) == AQ_ACCEPTED);
  memset(src, 0, 64);
  assert(aq_submit(&q, req, NULL, &bad) == AQ_BUSY && bad.slot == 4);
  assert(aq_cancel(&q, t[1]) == AQ_ACCEPTED && aq_retire(&q, t[1]) == AQ_BUSY);
  aq_job jobs[4];
  for (unsigned i = 0; i < 4; i++) {
    assert(aq_take(&q, &jobs[i]) == AQ_ACCEPTED && jobs[i].token.slot == i);
    for (int k = 0; k < 64; k++)
      assert(jobs[i].data[k] == 123);
  }
  assert(aq_cancelled(&q, t[1]));
  assert(aq_finish(&q, t[3], 64) == AQ_ACCEPTED);
  assert(aq_poll(&q, t[3], &r) == AQ_READY && r.length == 64 &&
         r.data[63] == 123);
  assert(aq_cancel(&q, t[3]) == AQ_ACCEPTED);
  assert(aq_cancel(&q, t[0]) == AQ_ACCEPTED && aq_retire(&q, t[0]) == AQ_BUSY);
  for (int i = 0; i < 3; i++)
    assert(aq_finish(&q, t[i], i == 2 ? 63 : 64) == AQ_ACCEPTED);
  for (int i = 3; i >= 0; i--) {
    assert(aq_poll(&q, t[i], &r) == (i == 2 ? AQ_FAILED : AQ_CANCELLED) &&
           !r.data && !r.length);
    if (i == 0)
      assert(aq_submit(&q, req, NULL, &bad) == AQ_BUSY);
    assert(aq_retire(&q, t[i]) == AQ_ACCEPTED &&
           aq_retire(&q, t[i]) == AQ_ERROR);
  }
  unsigned char span[2048];
  req.length = sizeof span;
  assert(aq_submit_span(&q, req, span, 2047, &bad) == AQ_ERROR);
  aq_token u;
  assert(aq_submit_span(&q, req, span, 2048, &u) == AQ_ACCEPTED);
  aq_delay w = {.delay = 60};
  assert(aq_step(&w, &q) == TAKE);
  assert(aq_finish(&q, t[0], 2048) == AQ_ERROR &&
         aq_cancel(&q, t[0]) == AQ_ERROR);
  assert(aq_retire(&q, t[0]) == AQ_ERROR && aq_poll(&q, t[0], &r) == AQ_ERROR);
  for (int i = 0; i < 92; i++) {
    assert(aq_step(&w, &q) == (i < 60 ? DEFER : STAGE));
    assert(aq_poll(&q, u, &r) == AQ_BUSY && !r.data && !r.length);
  }
  assert(aq_step(&w, &q) == FINISH && aq_poll(&q, u, &r) == AQ_READY);
  assert(r.session == 1 && r.offset == 21 && r.length == 2048 &&
         r.data == span);
  for (unsigned i = 0; i < 2048; i++)
    assert(r.data[i] == (unsigned char)(22 + i));
  assert(aq_finish(&q, u, 2048) == AQ_ERROR && aq_retire(&q, u) == AQ_ACCEPTED);
  req.length = 1;
  req.offset = UINT32_MAX - 1;
  assert(aq_submit(&q, req, NULL, &u) == AQ_ACCEPTED &&
         aq_take(&q, &j) == AQ_ACCEPTED);
  j.data[0] = 99;
  assert(aq_finish(&q, u, 1) == AQ_ACCEPTED && aq_poll(&q, u, &r) == AQ_READY &&
         r.data[0] == 99);
  assert(aq_retire(&q, u) == AQ_ACCEPTED);
  q.slots[q.push].generation = UINT32_MAX;
  assert(aq_submit(&q, req, NULL, &u) == AQ_ERROR);
  for (int i = 0; i < 32; i++)
    assert(!pool[0].pcm[i] && !pool[5].pcm[i]);
  printf("PASS full, FIFO, out-of-order finish, cancellation x3, stale ACTIVE, "
         "short, overflow, wrap refusal, guard cells, 2048-byte span; "
         "queue=%zu job=%zu token=%zu range=%zu\n",
         sizeof q, sizeof j, sizeof u, sizeof r);
}
