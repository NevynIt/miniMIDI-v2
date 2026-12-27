#ifndef MM_MANAGER255_H
#define MM_MANAGER255_H
#include "loader.h"
#include "scheduler.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef enum {
  SELECT255,
  STOP255,
  LOAD255,
  INIT255,
  READY255,
  START255
} command255;
typedef enum {
  OK255,
  MISSING255,
  WRONG255,
  ORDER255,
  STALE255,
  INVALID255
} result255;
typedef struct {
  uint32_t id;
  const plan236 *image;
} installed255;
typedef struct {
  const installed255 *catalog;
  unsigned count, cpu, base, cells;
  mm_cell *memory;
  sched_now timer;
  void *clock;
} config255;
typedef struct {
  config255 cfg;
  const installed255 *pending;
  unsigned loaded;
  uint64_t epoch;
  instance236 image;
  scheduler sched;
} manager255;
/* Zero initialize and set cfg once. Owner serializes commands and dispatch.
   SELECT uses id, START uses tick. All other commands ignore both. */
result255 command_255(manager255 *, command255, unsigned id,
                      const frame_tick *);
int dispatch255(manager255 *, const frame_tick *, const fw_midi *, unsigned,
                sched_trace *);
#ifdef __cplusplus
}
#endif
#endif
