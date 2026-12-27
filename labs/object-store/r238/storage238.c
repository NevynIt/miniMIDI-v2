#include "storage238.h"
#include <stddef.h>
_Static_assert(AQ_VERSION == 1 && FW_FRAMES == 32, "R215 v1");
enum { EMPTY, POSTED, ACK };
static bool writing(unsigned op) {
  return op == ST_WRITE || op == ST_STREAM_OUT;
}
bool st_init(st_store *s, mm_arena *a) {
  if (!s)
    return false;
  *s = (st_store){0};
  return aq_init(&s->queue, a);
}
bool st_mount(st_store *s, st_kind kind, unsigned char *base, uint32_t size,
              bool writable) {
  if (!s || s->online || s->session == UINT32_MAX || !size ||
      (unsigned)kind > ST_FILE || ((kind == ST_FILE) != (base == NULL)) ||
      (kind == ST_FLASH && writable))
    return false;
  for (unsigned i = 0; i < AQ_DEPTH; i++)
    if (s->loans[i].length)
      return false;
  s->base = base;
  s->size = size;
  s->kind = kind;
  s->writable = writable;
  s->online = true;
  s->session++;
  s->write_error = s->fail_next = false;
  s->delay = 0;
  return true;
}
void st_remove(st_store *s) { s->online = false; }
static bool overlaps(unsigned char *a, uint32_t n, unsigned char *b,
                     uint32_t m) {
  uintptr_t x = (uintptr_t)a, y = (uintptr_t)b;
  return x >= y ? x - y < m : y - x < n;
}
aq_status st_submit(st_store *s, st_op op, uint32_t off, unsigned char *buf,
                    uint32_t cap, uint32_t n, aq_token *t) {
  if (!s || !s->online || !t || (unsigned)op >= ST_FLUSH || !buf || !n ||
      n > ST_LIMIT || cap < n || off > s->size || n > s->size - off ||
      (writing(op) && !s->writable) || (op == ST_COPY && s->kind == ST_FILE) ||
      (s->base && overlaps(buf, n, s->base, s->size)))
    return AQ_ERROR;
  for (unsigned i = 0; i < AQ_DEPTH; i++) {
    st_loan l = s->loans[i];
    if (l.length && l.ptr && overlaps(buf, n, l.ptr, l.length))
      return AQ_BUSY;
  }
  aq_status v = aq_submit_span(&s->queue, (aq_request){s->session, op, off, n},
                               buf, cap, t);
  if (v == AQ_ACCEPTED)
    s->loans[t->slot] = (st_loan){buf, n, op};
  return v;
}
aq_status st_next(st_store *s, st_stream *c, unsigned char *buf, uint32_t cap,
                  uint32_t n, aq_token *t) {
  if (!s || !c || s->session != c->session)
    return AQ_ERROR;
  aq_status v = st_submit(s, c->writing ? ST_STREAM_OUT : ST_STREAM_IN, c->next,
                          buf, cap, n, t);
  if (v == AQ_ACCEPTED)
    c->next += n;
  return v;
}
aq_status st_flush(st_store *s, aq_token *t) {
  if (!s || !s->online || !s->writable)
    return AQ_ERROR;
  aq_status v =
      aq_submit(&s->queue, (aq_request){s->session, ST_FLUSH, 0, 1}, NULL, t);
  if (v == AQ_ACCEPTED)
    s->loans[t->slot] = (st_loan){NULL, 1, ST_FLUSH};
  return v;
}
aq_status st_poll(st_store *s, aq_token t, aq_range *r) {
  if (!s)
    return AQ_ERROR;
  aq_status v = aq_poll(&s->queue, t, r);
  if (v != AQ_READY)
    return v;
  if (!s->online || r->session != s->session) {
    r->data = NULL;
    r->session = r->length = r->offset = 0;
    return AQ_FAILED;
  }
  if (s->loans[t.slot].op == ST_FLUSH) {
    r->length = 0;
    r->data = NULL;
  }
  return v;
}
aq_status st_retire(st_store *s, aq_token t) {
  if (!s)
    return AQ_ERROR;
  aq_status v = aq_retire(&s->queue, t);
  if (v == AQ_ACCEPTED) {
    s->loans[t.slot].length = 0;
    s->loans[t.slot].ptr = NULL;
  }
  return v;
}
aq_status st_cancel(st_store *s, aq_token t) {
  return s ? aq_cancel(&s->queue, t) : AQ_ERROR;
}
static st_action finish(st_store *s, bool ok) {
  aq_job *j = &s->job;
  if (!ok && (writing(j->request.op) || j->request.op == ST_FLUSH))
    s->write_error = true;
  aq_finish(&s->queue, j->token, ok ? j->request.length : 0);
  s->active = false;
  return ok ? ST_PUBLISH : ST_FAIL;
}
st_action st_step(st_store *s) {
  if (!s->active) {
    if (aq_take(&s->queue, &s->job) != AQ_ACCEPTED)
      return ST_IDLE;
    s->active = true;
    s->left = s->delay;
    s->moved = 0;
    return ST_TAKE;
  }
  aq_job *j = &s->job;
  aq_request r = j->request;
  unsigned mail = __atomic_load_n(&s->mail, __ATOMIC_ACQUIRE);
  if (mail == POSTED)
    return ST_PENDING;
  if (mail == ACK)
    __atomic_store_n(&s->mail, EMPTY, __ATOMIC_RELEASE);
  if (!s->online || r.session != s->session ||
      aq_cancelled(&s->queue, j->token))
    return finish(s, false);
  if (mail == ACK)
    return finish(s, s->actual == r.length);
  if (s->left) {
    --s->left;
    return ST_STALL;
  }
  if (s->fail_next) {
    s->fail_next = false;
    return finish(s, false);
  }
  if (r.op == ST_FLUSH && s->write_error)
    return finish(s, false);
  if (s->kind == ST_FILE) {
    __atomic_store_n(&s->mail, POSTED, __ATOMIC_RELEASE);
    return ST_POST;
  }
  if (r.op == ST_FLUSH || s->moved == r.length)
    return finish(s, true);
  for (unsigned k = 0; k < ST_SLICE && s->moved < r.length; k++, s->moved++) {
    unsigned char *p = s->base + r.offset + s->moved;
    if (writing(r.op))
      *p = j->data[s->moved];
    else
      j->data[s->moved] = *p;
  }
  return ST_STAGE;
}
bool st_worker(st_store *s, st_io io, void *ctx) {
  if (__atomic_load_n(&s->mail, __ATOMIC_ACQUIRE) != POSTED)
    return false;
  aq_job *j = &s->job;
  s->actual = io ? io(ctx, (st_op)j->request.op, j->request.offset, j->data,
                      j->request.length)
                 : 0;
  __atomic_store_n(&s->mail, ACK, __ATOMIC_RELEASE);
  return true;
}
