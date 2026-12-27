#include "manager.h"
static uint32_t play(void *state, const fw_block *b) {
  return run236(state, b);
}
result255 command_255(manager255 *m, command255 op, unsigned id,
                      const frame_tick *t) {
  const config255 *c = &m->cfg;
  instance236 *x = &m->image;
  if (op == SELECT255) {
    m->pending = 0;
    if (!id || !c->catalog || c->count > 8)
      return INVALID255;
    const installed255 *hit = 0;
    for (unsigned i = 0; i < c->count; i++)
      if (c->catalog[i].id == id) {
        if (hit)
          return WRONG255;
        hit = c->catalog + i;
      }
    if (!hit)
      return MISSING255;
    const plan236 *p = hit->image;
    if (!p || p->version != 1 || p->cpu != c->cpu || p->base != c->base)
      return WRONG255;
    if (x->phase != EMPTY236 && x->phase != LIVE236 && x->phase != STOPPED236)
      return ORDER255;
    m->pending = hit;
    return OK255;
  }
  if (op == STOP255)
    return advance236(x, STOPPED236) == OK236 ? OK255 : ORDER255;
  if (op == LOAD255) {
    if (!m->pending || (x->phase != EMPTY236 && x->phase != STOPPED236))
      return ORDER255;
    mm_arena arena;
    instance236 next = {0};
    if (!mm_init(&arena, c->memory, c->cells))
      return INVALID255;
    if (prepare236(&next, m->pending->image, &arena, c->base, c->cpu) != OK236)
      return WRONG255;
    *x = next;
    m->loaded = m->pending->id;
    m->pending = 0;
    return OK255;
  }
  if (op == INIT255 || op == READY255)
    return advance236(x, op == INIT255 ? INIT236 : CONNECTED236) == OK236
               ? OK255
               : ORDER255;
  if (op != START255)
    return INVALID255;
  if (x->phase != CONNECTED236)
    return ORDER255;
  if (!t || t->block.rate != 48000 || t->block.first > UINT64_MAX - 32)
    return INVALID255;
  if (t->epoch <= m->epoch)
    return STALE255;
  sched_plan lanes[LANES] = {0};
  for (unsigned i = 0; i < LANES; i++) {
    lanes[i].now = c->timer;
    lanes[i].timer = c->clock;
    lanes[i].period = 100;
    lanes[i].pb = 80;
    lanes[i].margin = 20;
  }
  lanes[0].count = 1;
  lanes[0].job[0] = (sched_job){x, {FW_VERSION, play, 0, 0}, 80, 0};
  if (!sched_init(&m->sched, lanes, t))
    return INVALID255;
  if (advance236(x, LIVE236) != OK236)
    return ORDER255;
  m->epoch = t->epoch;
  return OK255;
}
int dispatch255(manager255 *m, const frame_tick *t, const fw_midi *events,
                unsigned n, sched_trace *out) {
  return m->image.phase == LIVE236 && n <= 4 &&
         sched_run(&m->sched, 0, t, events, n, 0, out);
}
