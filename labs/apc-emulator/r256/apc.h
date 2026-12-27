#ifndef MM_APC256_H
#define MM_APC256_H
#include "action.h"
#include "mm_comm.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { APC_VERSION = 1, APC_PENDING = 16, APC_LIGHTS = 55, APC_BUDGET = 8 };
typedef enum {
  APC_ROUTE,
  APC_LEVEL,
  APC_TRACK,
  APC_ROW,
  APC_TRANSPORT
} apc_kind;
typedef struct {
  uint8_t kind, index, shift;
  int8_t delta;
} apc_edit;
typedef struct {
  mc_session session;
  action_peer peer;
  uint32_t sequence, waiting, dropped;
  apc_edit fifo[APC_PENDING];
  uint16_t sent[APC_LIGHTS];
  uint8_t down[16], keys[16], pedal, head, count, next;
} apc_surface;
/* Hub registration order: five routes, two groups of four levels, flags.
 * IDs APC_BASE + index. Bind one fresh peer to one surface. */
#define APC_BASE 256u
void apc_open(apc_surface *, mc_session, action_peer);
mc_result apc_receive(apc_surface *, mc_link *, mc_window *music);
action_status apc_dispatch(apc_surface *, action_hub *);
bool apc_reply(apc_surface *, const action_result *);
mc_result apc_feedback(apc_surface *, const action_hub *, mc_link *, fw_clock);
void apc_repaint(apc_surface *);
/* After stopping ingress and retiring the peer, drain until count==0.
 * Deliver with the old source identity before reusing storage. */
void apc_release(apc_surface *, fw_clock, mc_window *music);
#ifdef __cplusplus
}
#endif
#endif
