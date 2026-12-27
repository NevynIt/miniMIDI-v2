#include "room.h"
bool room_connect(room *r, action_hub *h, mc_link *l) {
  if (!surface_attach(&r->remote, h, 1, l))
    return false;
  r->online = true;
  r->sequence = 0;
  // Leave delayed packets on the wire. Their old tickets must fail.
  return true;
}
bool room_leave(room *r, action_hub *h, mc_link *l) {
  if (!surface_detach(&r->remote, h, l))
    return false;
  r->online = false;
  return true;
}
action_status room_send(room *r, uint32_t id, uint32_t value, unsigned delay,
                        unsigned fault) {
  if (!r->online)
    return L03_OFFLINE;
  if (delay > 255 || fault > TWICE)
    return L03_REFUSED;
  if (r->count == ROOM_CAP)
    return L03_BUSY;
  if (r->sequence == UINT32_MAX)
    return L03_EXHAUSTED;
  action_request req = {r->remote.peer, ++r->sequence,
                        r->remote.applied.revision, id, value};
  r->queue[r->count++] =
      (room_packet){surface_encode(req), req.sequence, delay, fault};
  return L03_QUEUED;
}
room_trace room_step(room *r, action_hub *h, mc_link *l) {
  room_trace t = {0};
  unsigned ready = ROOM_CAP;
  for (unsigned i = 0; i < r->count; i++) {
    if (r->queue[i].wait)
      r->queue[i].wait--;
    else if (ready == ROOM_CAP)
      ready = i;
  }
  if (ready < r->count) {
    room_packet *p = &r->queue[ready];
    t.seq = p->seq;
    t.dropped = p->fault == LOSS;
    if (!t.dropped) {
      if (!r->online)
        t.received = L03_OFFLINE;
      else if (mc_put_bytes(l, l->session, MC_RX, &p->frame) != MC_OK)
        t.received = L03_ERROR;
      else
        t.received = surface_poll(h, &r->remote, l);
    }
    if (p->fault == TWICE)
      p->fault = NORMAL;
    else {
      for (unsigned j = ready + 1; j < r->count; j++)
        r->queue[j - 1] = r->queue[j];
      r->count--;
    }
  }
  t.retired = action_step(h, &t.result);
  if (r->online && !surface_refresh(&r->remote, h, l))
    t.received = L03_ERROR;
  return t;
}
