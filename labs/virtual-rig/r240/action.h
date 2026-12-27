#ifndef MM_ACTION240_H
#define MM_ACTION240_H
#include "async215.h"
#if FW_VERSION != 1 || AQ_VERSION != 1 || FW_FRAMES != 32
#error incompatible firmware contracts
#endif
#ifdef __cplusplus
extern "C" {
#endif
enum { ACTION_VERSION = 1, ACTION_CLIENTS = 2, ACTION_CAP = 8 };
typedef enum {
  L03_IDLE,
  L03_QUEUED,
  L03_APPLIED,
  L03_UNCHANGED,
  L03_STALE,
  L03_DUPLICATE,
  L03_OFFLINE,
  L03_UNKNOWN,
  L03_REFUSED,
  L03_BUSY,
  L03_EXHAUSTED,
  L03_ERROR
} action_status;
typedef struct {
  uint32_t epoch, client, ticket;
} action_peer;
typedef struct {
  action_peer peer;
  uint32_t sequence, expected, id, value;
} action_request;
typedef struct {
  uint32_t revision, count, values[ACTION_CAP];
} action_state;
typedef struct {
  action_status status;
  action_request request;
  action_state state;
} action_result;
/* A bounded pure reducer. Return false to refuse. Never reenter. */
typedef bool (*action_reduce)(uint32_t current, uint32_t requested,
                              uint32_t *actual);
typedef struct {
  uint32_t id, initial;
  action_reduce reduce;
} action_spec;
/* Private after initialization. One serialized owner, no live copying. */
typedef struct {
  aq_queue queue;
  uint32_t epoch, ticket[ACTION_CLIENTS], last[ACTION_CLIENTS];
  bool online[ACTION_CLIENTS];
  action_spec registry[ACTION_CAP];
  action_state state;
} action_hub;
bool action_init(action_hub *, mm_arena *, uint32_t epoch, const action_spec *,
                 uint32_t count);
bool action_connect(action_hub *, uint32_t client, action_peer *,
                    action_state *);
bool action_disconnect(action_hub *, action_peer);
bool action_read(const action_hub *, action_peer, action_state *);
action_status action_submit(action_hub *, action_request);
action_status action_step(action_hub *, action_result *);
#ifdef __cplusplus
}
#endif
#endif
