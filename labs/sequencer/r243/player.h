#ifndef MM_P06_PLAYER_H
#define MM_P06_PLAYER_H
#include "transport.h"
#include "memory.h"
#if P05_VERSION != 1 || MM_MEMORY_VERSION != 1
#error "P06 requires P05 v1 and E02-MEM v1"
#endif
#ifdef __cplusplus
extern "C" {
#endif
#define P06_VERSION 1u
#define P06_CAP 32u
#define P06_MIDI_WORD(status,a,b) (((uint32_t)(status)<<16)|((uint32_t)(a)<<8)|(b))
enum p06_kind {
  P06_SCENE, P06_INSTRUMENT, P06_EFFECT, P06_ROUTE, P06_PARAMETER, P06_MIDI
};
/* Ascending local tick, then kind. Tie order within kind is authored order.
   MIDI value = status:a:b. Other values are signed destination tokens. */
typedef struct {
  uint32_t tick;
  int32_t value;
  uint16_t target;
  uint8_t kind;
} p06_cue;
typedef struct {
  uint32_t version, revision, length;
  uint8_t loop, count;
  p06_cue cue[P06_CAP];
} p06_window;
typedef struct {
  p06_cue cue;
  uint8_t offset;
} p06_event;
typedef struct {
  frame_tick time;
  uint32_t revision, cursor;
  uint8_t count, running;
  p06_event event[P06_CAP];
} p06_batch;
enum p06_result { P06_OK, P06_EMPTY, P06_INVALID, P06_FULL, P06_TRACK };
/* One accepted P05 view. Optional exclusive current-block R207 writer
   for click impulses. Caller publishes after return. Output valid only on
   OK/EMPTY. Errors set count to zero and never touch the writer. */
int p06_play(const p06_window *, const p05_view *, const mm_write *, p06_batch *);
#ifdef __cplusplus
}
#endif
#endif
