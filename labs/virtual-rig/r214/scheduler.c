#include "scheduler.h"
static int valid(const sched_plan *p) {
  if (!p->now || !p->period || p->count > JOBS ||
      (uint64_t)p->pb + p->rr + p->service + p->margin > p->period)
    return 0;
  uint64_t sum = 0;
  for (unsigned i = 0; i < p->count; i++) {
    const sched_job *j = p->job + i;
    if (!j->state || j->entry.version != FW_VERSION ||
        (!j->entry.pb && !j->entry.rr) || !!j->entry.pb != !!j->pb_limit ||
        !!j->entry.rr != !!j->rr_limit || j->rr_limit > p->rr)
      return 0;
    sum += j->pb_limit;
  }
  return sum <= p->pb;
}
int sched_init(scheduler *s, const sched_plan p[LANES], const frame_tick *t) {
  if (!s || !p || !t || !t->block.rate || t->block.frames != FW_FRAMES ||
      t->block.first % FW_FRAMES)
    return 0;
  for (unsigned c = 0; c < LANES; c++) {
    if (!valid(p + c))
      return 0;
    for (unsigned i = 0; i < p[c].count; i++)
      for (unsigned d = 0; d <= c; d++)
        for (unsigned k = 0; k < (d == c ? i : p[d].count); k++)
          if (p[c].job[i].state == p[d].job[k].state)
            return 0;
  }
  for (unsigned c = 0; c < LANES; c++) {
    sched_lane *l = s->lane + c;
    l->plan = p[c];
    l->next = t->block.first;
    l->epoch = t->epoch;
    l->rate = t->block.rate;
    l->busy = l->cursor = 0;
  }
  return 1;
}
static uint64_t total(uint64_t a, uint32_t b) {
  return UINT64_MAX - a < b ? UINT64_MAX : a + b;
}
int sched_run(scheduler *s, unsigned core, const frame_tick *t,
              const fw_midi *e, uint32_t n, uint32_t external,
              sched_trace *out) {
  if (!s || core >= LANES || !t || !out || n > BATCH || (n && !e))
    return 0;
  sched_lane *l = s->lane + core;
  uint32_t free = 0;
  if (!__atomic_compare_exchange_n(&l->busy, &free, 1, 0, __ATOMIC_ACQUIRE,
                                   __ATOMIC_RELAXED))
    return 0;
  if (t->epoch != l->epoch || t->block.rate != l->rate ||
      t->block.frames != FW_FRAMES || t->block.first != l->next ||
      l->next > UINT64_MAX - FW_FRAMES) {
    __atomic_store_n(&l->busy, 0, __ATOMIC_RELEASE);
    return 0;
  }
  const sched_plan *p = &l->plan;
  const uint64_t begin = p->now(p->timer);
  *out = (sched_trace){.first = l->next, .rr_id = JOBS};
  fw_block b = {t->block, e, n};
  for (unsigned i = 0; i < p->count; i++) {
    const sched_job *j = p->job + i;
    if (!j->entry.pb)
      continue;
    out->order[out->count++] = i;
    uint64_t a = p->now(p->timer);
    out->word[i] = j->entry.pb(j->state, &b);
    out->cost[i] = p->now(p->timer) - a;
    if (out->cost[i] > j->pb_limit)
      out->over |= 1u << i;
  }
  unsigned i = l->cursor;
  for (unsigned k = 0; k < p->count; k++) {
    const sched_job *j = p->job + i;
    unsigned next = i + 1 == p->count ? 0 : i + 1;
    if (j->entry.rr) {
      uint64_t a = p->now(p->timer);
      uint32_t reserve = external > p->service ? external : p->service;
      if (out->over ||
          total(a - begin, reserve) > p->period - p->margin - j->rr_limit)
        out->deferred = 1;
      else {
        out->rr_id = i;
        out->rr_word = j->entry.rr(j->state, &b.clock);
        out->rr_cost = p->now(p->timer) - a;
        out->rr_over = out->rr_cost > j->rr_limit;
        l->cursor = next;
      }
      break;
    }
    i = next;
  }
  l->next += FW_FRAMES;
  out->elapsed = total(p->now(p->timer) - begin, external);
  out->miss = out->elapsed > p->period;
  __atomic_store_n(&l->busy, 0, __ATOMIC_RELEASE);
  return 1;
}
