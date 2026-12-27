#ifndef MM_SCHEDULER_H
#define MM_SCHEDULER_H
#include "clock.h"
#include "memory.h"
#if FW_VERSION != 1 || FRAME_CLOCK_VERSION != 1 || MM_MEMORY_VERSION != 1 ||   \
    FW_FRAMES != 32
#error incompatible provider
#endif
#ifdef __cplusplus
extern "C" {
#endif
enum { SCHED_VERSION = 1, LANES = 2, JOBS = 8, BATCH = 16 };
typedef uint64_t (*sched_now)(void *);
typedef struct {
  void *state;
  fw_entries entry;
  uint32_t pb_limit, rr_limit;
} sched_job;
typedef struct {
  sched_now now;
  void *timer;
  uint32_t period, pb, rr, service, margin;
  uint8_t count;
  sched_job job[JOBS];
} sched_plan;
typedef struct {
  sched_plan plan;
  uint64_t next, epoch;
  uint32_t rate, busy;
  uint8_t cursor;
} sched_lane;
typedef struct {
  sched_lane lane[LANES];
} scheduler;
typedef struct {
  uint64_t first, elapsed, cost[JOBS], rr_cost;
  uint32_t word[JOBS], rr_word;
  uint8_t order[JOBS], count, over, rr_id, rr_over, deferred, miss;
} sched_trace;
/* Quiescent setup. Active entries in array order. Limits use timer ticks.
   Each distinct mutable instance must have one unique non-null state. */
int sched_init(scheduler *, const sched_plan plans[LANES],
               const frame_tick *first);
/* Single attempt. Rejection leaves out untouched. IDs zero based, JOBS means no
   RR. Dispatch at release. elapsed includes measured interval and supplied
   external ticks. */
int sched_run(scheduler *, unsigned core, const frame_tick *, const fw_midi *,
              uint32_t count, uint32_t external, sched_trace *out);
#ifdef __cplusplus
}
#endif
#endif
