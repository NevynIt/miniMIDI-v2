#include "dummy.h"
#include "scheduler.h"
#ifdef __wasm__
#include <stddef.h>
void *memset(void *d, int v, size_t n) {
  while (n)
    ((unsigned char *)d)[--n] = v;
  return d;
}
void *memcpy(void *d, const void *s, size_t n) {
  while (n) {
    --n;
    ((unsigned char *)d)[n] = ((const unsigned char *)s)[n];
  }
  return d;
}
#endif
typedef struct {
  dummy_state rr;
  uint64_t *time;
  unsigned cost, step;
  fw_callable call;
  mm_track *track;
  unsigned sequence;
} state;
static uint64_t now(void *p) { return *(uint64_t *)p; }
static uint32_t nested(void *p, uint32_t a) {
  state *s = p;
  *s->time += 100;
  return dummy_call(p, a);
}
static uint32_t pb(void *p, const fw_block *b) {
  state *s = p;
  *s->time += s->cost;
  unsigned word = dummy_pb(p, b);
  if (s->call)
    word = s->call(p, word);
  mm_write w = {0};
  if (!mm_writer(s->track, &w))
    return 0;
  mm_output(&w, 0)[s->sequence] = (int16_t)(s->sequence + 1);
  mm_publish(&w);
  return word;
}
static uint32_t rr(void *p, const fw_clock *b) {
  state *s = p;
  *s->time += s->step;
  return dummy_rr(&s->rr, b);
}
static scheduler engine;
static state jobs[2][2];
static uint64_t timebase[2];
static mm_track tracks[2];
static _Alignas(64) mm_cell cells[8];
typedef struct {
  unsigned frame;
  fw_midi event;
} event;
static const event events[] = {
#include "events.inc"
};
uint32_t rows[8][14];
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x))                                                                  \
      return __LINE__;                                                         \
  } while (0)
int replay(unsigned inclusive, unsigned step) {
  frame_source clock;
  CHECK(frame_start(&clock, 1, 0, 48000));
  mm_arena a;
  CHECK(mm_init(&a, cells, 8));
  sched_plan plans[2] = {0};
  for (unsigned c = 0; c < 2; c++) {
    timebase[c] = 0;
    CHECK(mm_bind(&a, tracks + c, 4, 0, 0));
    plans[c] =
        (sched_plan){now, timebase + c, 1000, 700, 150, 100, 50, 2, {{0}}};
    for (unsigned i = 0; i < 2; i++) {
      state *s = &jobs[c][i];
      *s = (state){{10}, timebase + c, 200, 100, i ? 0 : nested, tracks + c, i};
      plans[c].job[i] =
          (sched_job){s, {FW_VERSION, pb, rr, s->call}, i ? 300 : 400, 150};
    }
  }
  CHECK(sched_init(&engine, plans, &clock.next));
  unsigned pos = 0, hash = 0;
  for (unsigned b = 0; b < 12500; b++) {
    frame_tick t;
    CHECK(frame_next(&clock, &t));
    fw_midi batch[BATCH];
    unsigned n = 0;
    while (pos < sizeof events / sizeof *events &&
           events[pos].frame < t.block.first + 32) {
      CHECK(n < BATCH);
      batch[n++] = events[pos++].event;
    }
    for (unsigned c = 0; c < 2; c++) {
      CHECK(mm_advance(tracks + c, b));
      jobs[c][0].cost = !c && b == 1 ? inclusive - 100 : 200;
      jobs[c][1].step = c && b == 1 ? step : 100;
      sched_trace r;
      CHECK(sched_run(&engine, c, &t, batch, n, 100, &r));
      CHECK(r.count == 2 && r.order[0] == 0 && r.order[1] == 1);
      CHECK(r.first == b * 32 && r.cost[1] == 200);
      CHECK(r.cost[0] == (!c && b == 1 ? inclusive : 300));
      CHECK(r.over == (!c && b == 1 && inclusive > 400) &&
            r.deferred == !!r.over);
      CHECK(r.rr_id ==
            (r.over ? JOBS : ((b - (!c && b > 1 && inclusive > 400)) & 1)));
      CHECK(r.rr_over == (c && b == 1 && step > 150));
      CHECK(r.miss ==
            ((!c && b == 1 && inclusive > 700) || (c && b == 1 && step > 400)));
      mm_read rd = {0};
      CHECK(mm_reader(tracks + c, &rd));
      CHECK(mm_input(&rd, 0)[0] == 1 && mm_input(&rd, 0)[1] == 2);
      mm_release(&rd);
      hash = hash * 31 + r.word[0] + r.word[1];
      if (b < 4) {
        unsigned *p = rows[2 * b + c];
        unsigned v[] = {b * 32,
                        c,
                        r.cost[0],
                        r.cost[1],
                        r.rr_id,
                        r.rr_cost,
                        engine.lane[c].cursor,
                        r.elapsed,
                        r.over,
                        r.deferred,
                        r.rr_over,
                        r.miss,
                        n,
                        r.rr_word};
        for (unsigned k = 0; k < 14; k++)
          p[k] = v[k];
      }
    }
  }
  CHECK(pos == 59);
  return hash ? 0 : 1;
}
#ifndef __wasm__
#include <stdio.h>
int main(void) {
  unsigned cases[][2] = {
      {300, 100}, {400, 150}, {401, 151}, {700, 400}, {701, 401}};
  for (unsigned i = 0; i < 5; i++) {
    int rc = replay(cases[i][0], cases[i][1]);
    if (rc) {
      fprintf(stderr, "failed line %d\n", rc);
      return 1;
    }
    for (unsigned j = 0; j < 8; j++)
      for (unsigned k = 0; k < 14; k++)
        printf("%u%c", rows[j][k], k == 13 ? '\n' : ',');
  }
  return 0;
}
#endif
