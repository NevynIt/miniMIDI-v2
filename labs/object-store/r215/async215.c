#include "async215.h"
#include <stddef.h>
_Static_assert(MM_MEMORY_VERSION == 1 && FW_VERSION == 1 &&
                   sizeof(mm_cell) == AQ_BYTES,
               "R207 v1");
enum { FREE, QUEUED, ACTIVE, DONE, FAILED };
static uint32_t state(aq_slot *s) {
  return __atomic_load_n(&s->state, __ATOMIC_ACQUIRE);
}
static void change(aq_slot *s, uint32_t v) {
  __atomic_store_n(&s->state, v, __ATOMIC_RELEASE);
}
static bool matches(aq_slot *s, aq_token t) {
  return t.generation && s->generation == t.generation;
}
bool aq_init(aq_queue *q, mm_arena *arena) {
  if (!q)
    return false;
  mm_cell *p = mm_reserve(arena, AQ_DEPTH);
  if (!p)
    return false;
  for (unsigned i = 0; i < AQ_DEPTH; i++)
    q->slots[i] = (aq_slot){.cells = p + i};
  q->push = q->pull = 0;
  return true;
}
static aq_status submit(aq_queue *q, aq_request r, const unsigned char *input,
                        unsigned char *span, uint32_t capacity, aq_token *out) {
  if (!q || !out || !r.session || !r.length || r.length > capacity ||
      r.offset > UINT32_MAX - r.length)
    return AQ_ERROR;
  aq_slot *s = &q->slots[q->push];
  if (state(s) != FREE)
    return AQ_BUSY;
  if (s->generation == UINT32_MAX)
    return AQ_ERROR;
  s->request = r;
  s->data = span ? span : (unsigned char *)s->cells;
  __atomic_store_n(&s->cancelled, 0, __ATOMIC_RELAXED);
  if (input)
    for (uint32_t i = 0; i < r.length; i++)
      s->data[i] = input[i];
  *out = (aq_token){q->push, ++s->generation};
  q->push = (q->push + 1) % AQ_DEPTH;
  change(s, QUEUED);
  return AQ_ACCEPTED;
}
aq_status aq_submit(aq_queue *q, aq_request r, const unsigned char *input,
                    aq_token *out) {
  return submit(q, r, input, NULL, AQ_BYTES, out);
}
aq_status aq_submit_span(aq_queue *q, aq_request r, unsigned char *span,
                         uint32_t cap, aq_token *out) {
  return span ? submit(q, r, NULL, span, cap, out) : AQ_ERROR;
}
aq_status aq_take(aq_queue *q, aq_job *job) {
  if (!q || !job)
    return AQ_ERROR;
  aq_slot *s = &q->slots[q->pull];
  if (state(s) != QUEUED)
    return AQ_BUSY;
  *job = (aq_job){{q->pull, s->generation}, s->request, s->data};
  q->pull = (q->pull + 1) % AQ_DEPTH;
  change(s, ACTIVE);
  return AQ_ACCEPTED;
}
/* Check state before generation on the worker side. Only ACTIVE pins identity.
 */
bool aq_cancelled(aq_queue *q, aq_token t) {
  if (!q || t.slot >= AQ_DEPTH)
    return true;
  aq_slot *s = &q->slots[t.slot];
  return state(s) != ACTIVE || !matches(s, t) ||
         __atomic_load_n(&s->cancelled, __ATOMIC_ACQUIRE);
}
aq_status aq_finish(aq_queue *q, aq_token t, uint32_t n) {
  if (!q || t.slot >= AQ_DEPTH)
    return AQ_ERROR;
  aq_slot *s = &q->slots[t.slot];
  if (state(s) != ACTIVE || !matches(s, t))
    return AQ_ERROR;
  change(s, n == s->request.length ? DONE : FAILED);
  return AQ_ACCEPTED;
}
aq_status aq_cancel(aq_queue *q, aq_token t) {
  if (!q || t.slot >= AQ_DEPTH)
    return AQ_ERROR;
  aq_slot *s = &q->slots[t.slot];
  if (!matches(s, t) || state(s) == FREE)
    return AQ_ERROR;
  __atomic_store_n(&s->cancelled, 1, __ATOMIC_RELEASE);
  return AQ_ACCEPTED;
}
aq_status aq_poll(aq_queue *q, aq_token t, aq_range *out) {
  if (!out)
    return AQ_ERROR;
  out->session = out->offset = out->length = 0;
  out->data = NULL;
  if (!q || t.slot >= AQ_DEPTH)
    return AQ_ERROR;
  aq_slot *s = &q->slots[t.slot];
  if (!matches(s, t))
    return AQ_ERROR;
  uint32_t v = state(s);
  if (v == FREE)
    return AQ_ERROR;
  if (v == ACTIVE || v == QUEUED)
    return AQ_BUSY;
  if (__atomic_load_n(&s->cancelled, __ATOMIC_ACQUIRE))
    return AQ_CANCELLED;
  if (v == FAILED)
    return AQ_FAILED;
  *out = (aq_range){s->request.session, s->request.offset, s->request.length,
                    s->data};
  return AQ_READY;
}
aq_status aq_retire(aq_queue *q, aq_token t) {
  aq_range scratch;
  aq_status v = aq_poll(q, t, &scratch);
  if (v == AQ_ERROR || v == AQ_BUSY)
    return v;
  change(&q->slots[t.slot], FREE);
  return AQ_ACCEPTED;
}
