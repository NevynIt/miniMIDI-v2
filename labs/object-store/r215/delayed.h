#ifndef AQ_DELAYED_H
#define AQ_DELAYED_H
#include "async215.h"
/* Host double. Each RR call does one take, defer, <=64 byte fill or finish.
   Counts turns, never polls a physical device. */
typedef struct {
  aq_job job;
  uint32_t delay, remaining, filled;
  bool active, fail;
} aq_delay;
enum { IDLE, TAKE, DEFER, STAGE, FINISH, ABORT };
static inline unsigned aq_step(aq_delay *w, aq_queue *q) {
  if (!w->active) {
    if (aq_take(q, &w->job) != AQ_ACCEPTED)
      return IDLE;
    w->active = true;
    w->remaining = w->delay;
    w->filled = 0;
    return TAKE;
  }
  aq_job j = w->job;
  if (aq_cancelled(q, j.token)) {
    aq_finish(q, j.token, 0);
    w->active = false;
    return ABORT;
  }
  if (w->remaining) {
    --w->remaining;
    return DEFER;
  }
  if (w->filled < j.request.length) {
    for (unsigned i = 0; i < AQ_BYTES && w->filled < j.request.length;
         i++, w->filled++)
      j.data[w->filled] =
          (unsigned char)(j.request.offset + w->filled + j.request.session);
    return STAGE;
  }
  aq_finish(q, j.token, w->fail ? 0 : j.request.length);
  w->active = false;
  return FINISH;
}
#endif
