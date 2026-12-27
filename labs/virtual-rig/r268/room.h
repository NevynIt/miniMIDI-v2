#ifndef MM_ROOM268
#define MM_ROOM268
#include "surface.h"
enum { ROOM_VERSION = 1, ROOM_CAP = 4 };
typedef enum { NORMAL, LOSS, TWICE } room_fault;
typedef struct {
  mc_frame frame;
  uint32_t seq;
  uint8_t wait, fault;
} room_packet;
typedef struct {
  surface_view remote;
  room_packet queue[ROOM_CAP];
  uint32_t count, sequence;
  bool online;
} room;
typedef struct {
  uint32_t seq;
  bool dropped;
  action_status received, retired;
  action_result result;
} room_trace;
// Zero-initialize. One serialized owner, dedicated remote seat 1 and byte link.
bool room_connect(room *, action_hub *, mc_link *);
bool room_leave(room *, action_hub *, mc_link *);
action_status room_send(room *, uint32_t id, uint32_t value, unsigned delay,
                        unsigned fault);
room_trace room_step(room *, action_hub *, mc_link *);
#endif
