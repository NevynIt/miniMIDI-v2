#include "surface.h"
_Static_assert(MC_VERSION == 1 && ACTION_VERSION == 1 &&
                   MC_BYTES >= 20 + 4 * ACTION_CAP,
               "contracts");
static mc_session session(action_peer p) {
  return (mc_session){p.client + 1, p.ticket};
}
static void put(mc_frame *f, uint32_t v) {
  for (unsigned i = 0; i < 4; i++)
    f->data[f->size++] = (uint8_t)(v >> (8 * i));
}
static uint32_t get(const mc_frame *f, unsigned word) {
  uint32_t v = 0;
  for (unsigned i = 0; i < 4; i++)
    v |= (uint32_t)f->data[4 * word + i] << (8 * i);
  return v;
}
bool surface_attach(surface_view *v, action_hub *h, uint32_t seat, mc_link *l) {
  if (!action_connect(h, seat, &v->peer, &v->applied))
    return false;
  if (l)
    mc_reset(l, session(v->peer));
  return true;
}
mc_frame surface_encode(action_request r) {
  mc_frame f = {0};
  put(&f, SURFACE_V1);
  put(&f, r.peer.epoch);
  put(&f, r.peer.ticket);
  put(&f, r.sequence);
  put(&f, r.expected);
  put(&f, r.id);
  put(&f, r.value);
  return f;
}
action_status surface_poll(action_hub *h, const surface_view *v, mc_link *l) {
  mc_frame f;
  mc_result result = mc_get_bytes(l, session(v->peer), MC_RX, &f);
  if (result == MC_EMPTY)
    return L03_IDLE;
  if (result != MC_OK)
    return L03_OFFLINE;
  if (f.size != SURFACE_INTENT || get(&f, 0) != SURFACE_V1)
    return L03_REFUSED;
  if (get(&f, 1) != v->peer.epoch || get(&f, 2) != v->peer.ticket)
    return L03_OFFLINE;
  return action_submit(h, (action_request){v->peer, get(&f, 3), get(&f, 4),
                                           get(&f, 5), get(&f, 6)});
}
// Synchronous snapshot round trip over an exclusively owned TX queue.
bool surface_refresh(surface_view *v, const action_hub *h, mc_link *l) {
  action_state s;
  if (!action_read(h, v->peer, &s))
    return false;
  if (!l) {
    v->applied = s;
    return true;
  }
  mc_frame f = {0};
  put(&f, SURFACE_V1);
  put(&f, v->peer.epoch);
  put(&f, v->peer.ticket);
  put(&f, s.revision);
  put(&f, s.count);
  for (unsigned i = 0; i < s.count; i++)
    put(&f, s.values[i]);
  mc_session id = session(v->peer);
  if (mc_put_bytes(l, id, MC_TX, &f) != MC_OK ||
      mc_get_bytes(l, id, MC_TX, &f) != MC_OK)
    return false;
  if (f.size != 20 + 4 * s.count || get(&f, 0) != SURFACE_V1 ||
      get(&f, 1) != v->peer.epoch || get(&f, 2) != v->peer.ticket ||
      get(&f, 3) != s.revision || get(&f, 4) != s.count)
    return false;
  for (unsigned i = 0; i < s.count; i++)
    if (get(&f, 5 + i) != s.values[i])
      return false;
  v->applied = s;
  return true;
}
bool surface_detach(surface_view *v, action_hub *h, mc_link *l) {
  if (!action_disconnect(h, v->peer))
    return false;
  if (l)
    mc_reset(l, (mc_session){0});
  return true;
}
