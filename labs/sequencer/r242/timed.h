#ifndef MM_TIMED_MIDI_H
#define MM_TIMED_MIDI_H
#include "transport.h"
#include "memory.h"
#include "mm_comm.h"
#if P05_VERSION != 1 || MC_VERSION != 1 || MM_MEMORY_VERSION != 1 || MC_EVENTS != 16
#error "P02 requires v1 P05, HAL-COMM and E02-MEM"
#endif
#ifdef __cplusplus
extern "C" {
#endif
#define P02_VERSION 1u
#define P02_CAP 16u
enum p02_mode { P02_ARP, P02_AUTO, P02_HIT };
enum p02_order { P02_UP, P02_DOWN, P02_BOUNCE, P02_OCTAVES };
enum p02_result { P02_OK, P02_INVALID, P02_CLOCK, P02_LIMIT };
typedef struct {
  uint32_t interval, gate, delay; /* all ticks or all audio frames */
  uint8_t frames, mode, order, taps;
  mc_event root; /* AUTO only: channel Note On with positive velocity */
} p02_config;
typedef struct { uint64_t due; mc_event event; } p02_pending;
typedef struct {
  p02_config config;
  uint64_t epoch, next, time, step_due, unit;
  uint32_t rate, step;
  uint8_t count, held, enabled, running, peak;
  mc_event keys[P02_CAP];
  p02_pending queue[P02_CAP];
} p02_state;
typedef struct {
  mc_window midi;
  uint8_t offset[MC_EVENTS]; /* local trace only */
  uint8_t refused, high;
} p02_batch;
int p02_init(p02_state *,const frame_tick *,p02_config);
/* Supply the first tick again through P05. Offsets optional (default 0).
   A current R207 modulation lease enables CC74 before AUTO notes.
   OK and LIMIT both consume this block. Always forward their full batch. */
int p02_block(p02_state *,const p05_view *,const mc_window *,const uint8_t *offset,
              const mm_read *modulation,p02_batch *);
#ifdef __cplusplus
}
#endif
#endif
