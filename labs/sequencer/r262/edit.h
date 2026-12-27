#ifndef MM_L04_EDIT_H
#define MM_L04_EDIT_H
#include "player.h"
#include "async215.h"
#if P06_VERSION != 1 || AQ_VERSION != 1
#error "L04 requires P06 and E02-ASYNC v1"
#endif
#ifdef __cplusplus
extern "C" {
#endif
#define L04_VERSION 1u
#define L04_ROWS 96u
#define L04_PATTERNS 8u
#define L04_NONE 3u
typedef struct {
  uint64_t frame; /* original input frame, independent of edited musical time */
  uint32_t id;
  p06_cue cue;    /* local tick, target is source lane for recorded MIDI */
  uint8_t pattern;
} l04_row;
typedef struct {
  uint32_t length[L04_PATTERNS];
  uint8_t order[L04_PATTERNS], slots, loop, count;
  l04_row row[L04_ROWS];
} l04_score;
typedef struct {
  l04_score score;
  p06_window window;
} l04_bank;
typedef struct {
  aq_queue queue;
  l04_bank bank[3];
  aq_token token;
  uint64_t epoch, due;
  uint32_t serial;
  uint8_t active, parent, pending, undo;
} l04_editor;
typedef struct {
  aq_job job;
  uint32_t base;
  unsigned slot, index;
  int busy;
} l04_worker;
enum l04_result { L04_OK, L04_BUSY, L04_INVALID, L04_FULL, L04_EMPTY,
                  L04_MORE, L04_CANCELLED, L04_FAILED, L04_EARLY };
/* Scores are zero-initialized caller storage. Keep IDs unique and nonzero. */
int l04_record(l04_score *, uint32_t id, uint64_t frame, uint8_t pattern,
               uint32_t tick, uint16_t source, fw_midi message);
int l04_put(l04_score *, l04_row row, int replace);
int l04_remove(l04_score *, uint32_t id);
int l04_export(const l04_score *, unsigned index, l04_row *out);
/* One coordinator and one zero-initialized worker. Initialize quiescently.
   Submit copies a complete score. NULL score requests one-level undo. */
int l04_init(l04_editor *, mm_arena *, uint64_t epoch);
int l04_submit(l04_editor *, const l04_score *, uint64_t earliest_frame);
int l04_cancel(l04_editor *);
/* Worker only. Each invocation handles up to eight row visits. */
int l04_step(l04_editor *, l04_worker *);
/* Coordinator only. Call between jobs after all previous reads retire.
   Published bank borrowed until the next successful apply. */
int l04_apply(l04_editor *, const frame_tick *);
const l04_bank *l04_current(const l04_editor *);
#ifdef __cplusplus
}
#endif
#endif
