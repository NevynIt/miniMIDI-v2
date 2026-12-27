#ifndef MM_TRANSPORT_H
#define MM_TRANSPORT_H
#include "clock.h"
#if FRAME_CLOCK_VERSION != 1
#error "Requires R206 clock v1"
#endif
#ifdef __cplusplus
extern "C" {
#endif
#define P05_VERSION 1u
#define P05_CAP 8u
#define P05_QUARTER 2880000u
enum p05_sync { P05_INTERNAL, P05_FOLLOW, P05_FREE };
enum p05_op { P05_TEMPO, P05_METER, P05_SEEK, P05_REWIND,
              P05_SPP=242, P05_PULSE=248, P05_START=250,
              P05_CONTINUE=251, P05_STOP=252 };
typedef struct {
  uint64_t value; /* milli-BPM, numerator*256+denominator, ticks or SPP */
  uint8_t offset, op;
} p05_event;
typedef struct {
  uint64_t phase; /* exact ticks times sample rate */
  uint32_t speed, crossed; /* milli-BPM, distance since previous rendered frame */
  uint8_t numerator, denominator, running, sync;
} p05_point;
typedef struct {
  uint64_t epoch, next, pulses[6];
  p05_point pos;
  uint32_t rate, target, slew;
  uint8_t count, head;
} p05_state;
typedef struct { frame_tick time; p05_point at[FW_FRAMES]; } p05_view;
typedef struct { uint64_t tick, bar; uint32_t beat, within; } p05_score;
enum p05_result { P05_OK, P05_CLOCK, P05_FULL, P05_INVALID, P05_END };
/* First tick binds epoch and start. Pass that same tick to p05_block.
   Separate caller-owned storage. On refusal neither state nor view changes. */
int p05_init(p05_state *, const frame_tick *);
int p05_block(p05_state *, const frame_tick *, const p05_event *, unsigned, p05_view *);
/* Query only an accepted view at offset 0..31. Bar and beat are zero-based. */
p05_score p05_position(const p05_view *, unsigned offset);
int p05_due(const p05_view *, unsigned offset, uint64_t tick);
#ifdef __cplusplus
}
#endif
#endif
