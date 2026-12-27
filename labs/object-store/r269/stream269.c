#include "stream269.h"
_Static_assert(ST_VERSION == 1 && FW_FRAMES == 32 && P24_BATCH * 64 <= ST_LIMIT,
               "storage v1");
static unsigned min2(unsigned a, unsigned b) { return a < b ? a : b; }
static unsigned wrap(const p24 *s, unsigned i) {
  return i >= s->capacity ? i - s->capacity : i;
}
static bool mounted(const p24 *s) {
  return s->hal->online && s->hal->session == s->session;
}
static void fail(p24 *s) { s->state = s->pending ? P24_ABORT : P24_ERROR; }
bool p24_open(p24 *s, st_store *h, unsigned char *ram, uint32_t bytes,
              uint32_t base, uint32_t blocks, uint32_t low, uint32_t high,
              bool writer, bool loop) {
  if (!s || !h || !h->online || !ram || !blocks || base > h->size ||
      blocks > (h->size - base) / 64 || bytes % 64 || bytes / 64 > P24_MAX ||
      !low || low >= high || high > bytes / 64 ||
      (writer && (!h->writable || loop || h->write_error)))
    return false;
  if (h->base) {
    uintptr_t x = (uintptr_t)ram, y = (uintptr_t)h->base;
    if (x >= y ? x - y < h->size : y - x < bytes)
      return false;
  }
  *s = (p24){.hal = h,
             .ram = ram,
             .base = base,
             .total = blocks,
             .capacity = bytes / 64,
             .low = low,
             .high = high,
             .session = h->session,
             .writer = writer,
             .loop = loop,
             .refill = !writer,
             .state = writer ? P24_READY : P24_PRIME};
  return true;
}
bool p24_arm(p24 *s, uint64_t frame) {
  if (s->state != P24_READY || frame % 32 || !mounted(s))
    return false;
  s->start = frame;
  s->state = P24_ARMED;
  return true;
}
void p24_stop(p24 *s) {
  if (s->state > P24_LIVE)
    return;
  if (s->writer) {
    s->state = P24_DRAIN;
    return;
  }
  if (s->pending)
    st_cancel(s->hal, s->token);
  s->state = P24_DONE;
}
bool p24_seek(p24 *s, uint32_t block) {
  if (s->writer || s->state != P24_DONE || s->pending || block >= s->total ||
      !mounted(s))
    return false;
  s->position = s->next = block;
  s->head = s->used = 0;
  s->refill = true;
  s->state = P24_PRIME;
  return true;
}
static void complete(p24 *s) {
  aq_range r;
  aq_status v = st_poll(s->hal, s->token, &r);
  if (v == AQ_BUSY)
    return;
  unsigned n = s->pending;
  s->pending = 0;
  if (st_retire(s->hal, s->token) != AQ_ACCEPTED) {
    s->state = P24_ERROR;
    return;
  }
  if (s->state == P24_DONE)
    return;
  if (s->state == P24_ABORT || v != AQ_READY || r.session != s->session) {
    fail(s);
    return;
  }
  if (s->flush) {
    s->state = P24_DONE;
    return;
  }
  if (r.offset != s->base + 64 * s->next || r.length != 64 * n) {
    fail(s);
    return;
  }
  s->next += n;
  if (s->loop && s->next == s->total)
    s->next = 0;
  if (s->writer) {
    s->head = wrap(s, s->head + n);
    s->used -= n;
    if (s->used <= s->low)
      s->refill = false;
  } else {
    s->used += n;
    if (s->used >= s->high || s->next == s->total) {
      s->refill = false;
      if (s->state == P24_PRIME)
        s->state = P24_READY;
    }
  }
}
void p24_service(p24 *s) {
  if (!s->pending && (s->state == P24_DONE || s->state == P24_ERROR))
    return;
  if (!mounted(s) && s->state != P24_DONE)
    fail(s);
  if (s->pending) {
    if (s->state == P24_ABORT)
      st_cancel(s->hal, s->token);
    st_step(s->hal);
    complete(s);
    return;
  }
  if (s->state == P24_ERROR)
    return;
  if (s->writer && s->state == P24_DRAIN && !s->used) {
    aq_status v = st_flush(s->hal, &s->token);
    if (v == AQ_ACCEPTED) {
      s->flush = true;
      s->pending = 1;
    } else if (v != AQ_BUSY)
      fail(s);
    return;
  }
  if (s->writer ? (s->used >= s->high || s->state == P24_DRAIN)
                : s->used <= s->low)
    s->refill = true;
  if (!s->refill || s->next == s->total)
    return;
  unsigned i = s->writer ? s->head : wrap(s, s->head + s->used);
  unsigned n =
      min2(min2(s->capacity - i, P24_BATCH),
           min2(s->total - s->next, s->writer ? s->used : s->high - s->used));
  if (!n)
    return;
  aq_status v = st_submit(s->hal, s->writer ? ST_STREAM_OUT : ST_STREAM_IN,
                          s->base + 64 * s->next, s->ram + 64 * i, n * 64,
                          n * 64, &s->token);
  if (v == AQ_ACCEPTED)
    s->pending = n;
  else if (v != AQ_BUSY)
    fail(s);
}
bool p24_block(p24 *s, uint64_t frame, unsigned char data[64]) {
  if (!mounted(s) && s->state <= P24_DRAIN)
    fail(s);
  if (s->state == P24_ARMED && frame >= s->start) {
    if (frame == s->start)
      s->state = P24_LIVE;
    else
      fail(s);
  }
  if (s->state == P24_LIVE) {
    if (s->writer) {
      if (s->used == s->capacity) {
        ++s->misses;
        fail(s);
        return false;
      }
      unsigned i = wrap(s, s->head + s->used);
      for (unsigned k = 0; k < 64; k++)
        s->ram[64 * i + k] = data[k];
      s->used++;
    } else if (s->used) {
      for (unsigned k = 0; k < 64; k++)
        data[k] = s->ram[64 * s->head + k];
      s->head = wrap(s, s->head + 1);
      s->used--;
    } else {
      ++s->misses;
      for (unsigned k = 0; k < 64; k++)
        data[k] = 0;
      return false;
    }
    if (++s->position == s->total) {
      if (s->loop)
        s->position = 0;
      else
        s->state = s->writer ? P24_DRAIN : P24_DONE;
    }
    return true;
  }
  if (!s->writer)
    for (unsigned k = 0; k < 64; k++)
      data[k] = 0;
  return false;
}
