#ifndef MM_CONSOLE261_H
#define MM_CONSOLE261_H
#include "action.h"
#include "mm_comm.h"
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { I11_VERSION = 1, I11_HEAP = 32768, I11_COUNT = 128, I11_TURNS = 8 };
typedef enum {
  I_IDLE,
  I_LOADED,
  I_SLICE,
  I_WAIT,
  I_DONE,
  I_LIMIT,
  I_MEMORY,
  I_DENIED,
  I_BUSY,
  I_ERROR,
  I_TX_BUSY,
  I_SENT,
  I_PERFORMANCE,
  I_STALE
} i11_status;
typedef struct {
  struct lua_State *vm;
  mc_link *link;
  mc_session session;
  action_hub *hub;
  action_peer peer;
  action_request request;
  mc_frame reply;
  size_t used, peak;
  uint32_t sequence, actual, turns;
  bool pending;
  i11_status fault;
} i11_console;
// Zero initialize. Dedicated ticket and session. Owner serializes calls.
bool i11_attach(i11_console *, mc_link *, mc_session, action_hub *, action_peer);
i11_status i11_step(i11_console *, bool performance);
bool i11_feedback(i11_console *, const action_result *);
void i11_detach(i11_console *);
#ifdef __cplusplus
}
#endif
#endif
