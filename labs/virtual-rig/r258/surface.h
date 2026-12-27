#ifndef MM_SURFACE_H
#define MM_SURFACE_H
#include "action.h"
#include "mm_comm.h"
enum { SURFACE_V1 = 1, SURFACE_INTENT = 28 };
typedef struct {
  action_peer peer;
  action_state applied;
  uint32_t page;
} surface_view;
// Owner serializes calls. Link is dedicated to this remote seat.
bool surface_detach(surface_view *, action_hub *, mc_link *);
bool surface_attach(surface_view *, action_hub *, uint32_t seat, mc_link *);
mc_frame surface_encode(action_request);
action_status surface_poll(action_hub *, const surface_view *, mc_link *);
bool surface_refresh(surface_view *, const action_hub *, mc_link *);
#endif
