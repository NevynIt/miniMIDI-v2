#ifndef MM220_PANEL_H
#define MM220_PANEL_H
#include "control.h"
#if HC_VERSION != 1 || HC_MAX != 25
#error Requires R210 v1
#endif
#ifdef __cplusplus
extern "C" {
#endif
#define PANEL_VERSION 1u
#define PANEL_MAX (15u + HC_MAX)
typedef enum {
  PANEL_TAP = 1,
  PANEL_HOLD,
  PANEL_END,
  PANEL_TURN,
  PANEL_CANCEL,
  PANEL_LOST
} panel_kind;
typedef enum {
  PANEL_OK,
  PANEL_INVALID,
  PANEL_STALE,
  PANEL_TIME,
  PANEL_EDGE
} panel_result;
typedef struct {
  uint64_t frame;
  int32_t delta;
  uint8_t kind, id, page, focus, shift;
} panel_action;
typedef struct {
  uint32_t session;
  uint16_t device, count;
  panel_action actions[PANEL_MAX];
} panel_output;
typedef struct {
  uint64_t pressed;
  uint8_t id, page, focus, shift, held;
} panel_press;
typedef struct {
  uint64_t through;
  uint32_t session, threshold;
  uint16_t device, down;
  uint8_t modifier, count, online;
  panel_press keys[15];
} panel_state;

/* Zero-initialize each instance. Configure on attachment, after any loss. */
panel_result panel_open(panel_state *, uint16_t device, uint32_t session,
                        uint8_t modifier, uint32_t hold_frames);
/* One RR turn. Through is inclusive, in absolute R210 frames. Input and
 * output are borrowed, disjoint, and never retained. Empty batches tick holds.
 * Page/focus are local application tokens captured on button down. */
panel_result panel_rr(panel_state *, const hc_batch *, uint64_t through,
                      uint8_t page, uint8_t focus, panel_output *);
#ifdef __cplusplus
}
#endif
#endif
