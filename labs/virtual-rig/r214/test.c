#define _XOPEN_SOURCE 700
#include "scheduler.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
static scheduler s;
static pthread_barrier_t gate;
static frame_tick tick = {9, {0, 48000, 32}};
static unsigned calls[2];
static uint64_t now(void *unused) {
  (void)unused;
  return 0;
}
static uint32_t slow(void *v, const fw_block *b) {
  (void)b;
  unsigned *p = v;
  if (!(*p)++ && p == calls) {
    pthread_barrier_wait(&gate);
    pthread_barrier_wait(&gate);
  }
  return *p;
}
static uint32_t step(void *v, const fw_clock *t) {
  (void)t;
  return *(unsigned *)v;
}
static void *run(void *unused) {
  (void)unused;
  sched_trace tr;
  assert(sched_run(&s, 0, &tick, NULL, 0, 0, &tr));
  assert(tr.count == 1 && tr.rr_id == 0 && tr.rr_word == 1);
  return NULL;
}
int main(void) {
  sched_plan plans[2] = {0};
  for (unsigned i = 0; i < 2; i++) {
    plans[i] =
        (sched_plan){now, NULL, 100,
                     50,  30,   10,
                     10,  1,    {{calls + i, {1, slow, step, NULL}, 50, 30}}};
  }
  assert(sched_init(&s, plans, &tick));
  plans[1].job[0].state = calls;
  assert(!sched_init(&s, plans, &tick));
  plans[1].job[0].state = calls + 1;
  plans[1].job[0].pb_limit++;
  assert(!sched_init(&s, plans, &tick));
  plans[1].job[0].pb_limit--;
  plans[1].job[0].rr_limit++;
  assert(!sched_init(&s, plans, &tick));
  plans[1].job[0].rr_limit--;
  plans[1].margin++;
  assert(!sched_init(&s, plans, &tick));
  sched_trace r = {.count = 88};
  assert(!sched_run(&s, 0, &tick, NULL, BATCH + 1, 0, &r));
  assert(!pthread_barrier_init(&gate, NULL, 2));
  pthread_t thread;
  assert(!pthread_create(&thread, NULL, run, NULL));
  pthread_barrier_wait(&gate);
  assert(!sched_run(&s, 0, &tick, NULL, 0, 0, &r) && r.count == 88);
  assert(sched_run(&s, 1, &tick, NULL, 0, 61, &r) && r.deferred && !r.miss);
  pthread_barrier_wait(&gate);
  assert(!pthread_join(thread, NULL));
  assert(!sched_run(&s, 0, &tick, NULL, 0, 0, &r));
  assert(calls[0] == 1 && calls[1] == 1);
  tick.block.first = 32;
  assert(sched_run(&s, 1, &tick, NULL, 0, 101, &r) && r.deferred && r.miss);
  tick.block.first = 64;
  assert(sched_run(&s, 1, &tick, NULL, 0, 0, &r) && r.rr_id == 0 && !r.miss);
  unsigned states[JOBS] = {0};
  plans[1] = (sched_plan){.now = now, .period = 100};
  plans[0].count = JOBS;
  for (unsigned i = 0; i < JOBS; i++) {
    plans[0].job[i] =
        (sched_job){states + i,
                    {1, slow, i == 3 || i == 7 ? step : NULL, NULL},
                    6,
                    i == 3 || i == 7 ? 30 : 0};
  }
  fw_midi batch[BATCH] = {0};
  assert(sched_init(&s, plans, &tick));
  for (unsigned i = 0; i < 32; i++) {
    assert(!sched_run(&s, 0, &tick, batch, BATCH + 1, 0, &r));
    assert(sched_run(&s, 0, &tick, batch, BATCH, 0, &r));
    assert(r.count == JOBS && r.rr_id == (i % 2 ? 7 : 3));
    for (unsigned j = 0; j < JOBS; j++)
      assert(r.order[j] == j && states[j] == i + 1);
    assert(sched_run(&s, 1, &tick, NULL, 0, 0, &r) && !r.count &&
           r.rr_id == JOBS);
    tick.block.first += 32;
  }
  puts("PASS 8 PB jobs, 16 events, sparse RR rotation, empty peer");
  puts("PASS admission, alias, concurrent refusal, peer progress, duplicate "
       "tick, reserve and recovery");
  printf("PC bytes scheduler %zu trace %zu\n", sizeof s, sizeof r);
}
