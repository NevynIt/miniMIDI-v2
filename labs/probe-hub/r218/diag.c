#include "diag.h"
#define READ(x) __atomic_load_n(&(x), __ATOMIC_RELAXED)
#define PEER(x) __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define PUBLISH(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)
_Static_assert((DIAG_DEPTH & (DIAG_DEPTH - 1)) == 0, "ring mask");
/* Exactly one writer per counter, no atomic RMW retry or runtime lock. */
static void count(uint32_t *p) {
  uint32_t v = READ(*p);
  if (v != UINT32_MAX)
    __atomic_store_n(p, v + 1, __ATOMIC_RELAXED);
}
void diag_irq(diag_ring *r) { count(&r->irq); }
mc_result diag_log(diag_ring *r, const fw_clock *clock, uint32_t word, int over,
                   int under) {
  if (over)
    count(&r->overrun);
  if (under)
    count(&r->underrun);
  uint32_t w = READ(r->cursor.write);
  if (w - PEER(r->cursor.read) == DIAG_DEPTH) {
    count(&r->dropped);
    return MC_BUSY;
  }
  diag_record *p = &r->records[w % DIAG_DEPTH];
  p->frame = clock->first;
  p->word = word;
  PUBLISH(r->cursor.write, w + 1);
  return MC_OK;
}
static void le(uint8_t *p, uint32_t v) {
  for (unsigned i = 0; i < 4; i++) {
    p[i] = (uint8_t)v;
    v >>= 8;
  }
}
mc_result diag_step(diag_ring *r, diag_sink *s, mc_link *link,
                    mc_session session) {
  if (!session.id || !session.generation || link->session.id != session.id ||
      link->session.generation != session.generation)
    return MC_DOWN;
  mc_frame *reply = &s->reply;
  if (s->owner.id != session.id || s->owner.generation != session.generation) {
    s->owner = session;
    reply->size = 0;
  }
  if (!reply->size) {
    mc_frame cmd;
    mc_result got = mc_get_bytes(link, session, MC_RX, &cmd);
    if (got == MC_OK) {
      if (cmd.size == 2 && cmd.data[0] == '?' && cmd.data[1] == '\n') {
        reply->size = 17;
        reply->data[0] = 'S';
        le(reply->data + 1, READ(r->overrun));
        le(reply->data + 5, READ(r->underrun));
        le(reply->data + 9, READ(r->irq));
        le(reply->data + 13, READ(r->dropped));
      } else {
        reply->size = 1;
        reply->data[0] = '!';
      }
    } else if (got != MC_EMPTY)
      return got;
  }
  if (reply->size) {
    mc_result sent = mc_put_bytes(link, session, MC_TX, reply);
    if (sent == MC_OK)
      reply->size = 0;
    return sent;
  }
  uint32_t i = READ(r->cursor.read);
  if (i == PEER(r->cursor.write))
    return MC_EMPTY;
  const diag_record *p = &r->records[i % DIAG_DEPTH];
  mc_frame msg;
  msg.size = 13;
  msg.data[0] = 'T';
  le(msg.data + 1, (uint32_t)p->frame);
  le(msg.data + 5, (uint32_t)(p->frame >> 32));
  le(msg.data + 9, p->word);
  mc_result sent = mc_put_bytes(link, session, MC_TX, &msg);
  if (sent == MC_OK)
    PUBLISH(r->cursor.read, i + 1);
  return sent;
}
