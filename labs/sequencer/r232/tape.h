#ifndef MM_P21_TAPE_H
#define MM_P21_TAPE_H
#include "clock.h"
#include "memory.h"
#if FRAME_CLOCK_VERSION != 1 || MM_MEMORY_VERSION != 1
#error "P21 requires R206 and R207 v1"
#endif
#ifdef __cplusplus
extern "C" {
#endif
#define P21_VERSION 1u
#define P21_MAX_FRAMES 192000u
enum p21_cmd { P21_NONE, P21_CAPTURE, P21_PLAY, P21_DUB, P21_UNDO, P21_STOP };
enum p21_status { P21_OK, P21_RANGE, P21_SPACE, P21_CLOCK, P21_LEASE,
                  P21_BUSY, P21_EMPTY, P21_STARVED };
typedef struct {
  uint64_t epoch, first;
  uint32_t id, frames, rate, clips;
  const mm_cell *left, *right;
} p21_take;
typedef struct {
  mm_cell *base;
  uint64_t epoch, next;
  uint32_t rate, frames, cells, head, gain, serial;
  p21_take bank[3];
  uint8_t active, parent, writing, queued, running;
} p21_tape;
/* Setup only. Bind to the first tick. State is single-owner, fields read-only
   between calls. Take buffers borrowed until the next block call. */
int p21_init(p21_tape *, mm_arena *, const frame_tick *, uint32_t frames);
const p21_take *p21_current(const p21_tape *);
/* One command at block entry. DUB/UNDO apply before the next head zero.
   Inputs and outputs are paired leases on distinct current-block tracks.
   Both inputs NULL for tape alone. Owner retires leases after return. */
int p21_block(p21_tape *, const frame_tick *, const mm_read *left, const mm_read *right,
              const mm_write *out_l, const mm_write *out_r, unsigned command, unsigned feedback);
#ifdef __cplusplus
}
#endif
#endif
