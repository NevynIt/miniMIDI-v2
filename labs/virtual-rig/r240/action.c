#include "action.h"
#include <stddef.h>
_Static_assert(sizeof(action_request) <= AQ_BYTES, "request exceeds staging");
bool action_init(action_hub *h, mm_arena *a, uint32_t epoch,
                 const action_spec *s, uint32_t n) {
  if (!h || !a || !epoch || !s || !n || n > ACTION_CAP)
    return false;
  for (unsigned i = 0; i < n; i++) {
    if (!s[i].reduce || !s[i].id)
      return false;
    for (unsigned j = 0; j < i; j++)
      if (s[j].id == s[i].id)
        return false;
  }
  if (!aq_init(&h->queue, a))
    return false;
  h->epoch = epoch;
  for (unsigned i = 0; i < ACTION_CLIENTS; i++) {
    h->ticket[i] = h->last[i] = 0;
    h->online[i] = false;
  }
  h->state = (action_state){.count = n};
  for (unsigned i = 0; i < n; i++) {
    h->registry[i] = s[i];
    h->state.values[i] = s[i].initial;
  }
  return true;
}
static bool connected(const action_hub *h, action_peer p) {
  return h && p.client < ACTION_CLIENTS && h->online[p.client] &&
         p.epoch == h->epoch && p.ticket == h->ticket[p.client];
}
bool action_connect(action_hub *h, uint32_t c, action_peer *p,
                    action_state *s) {
  if (!h || !p || !s || c >= ACTION_CLIENTS || h->ticket[c] == UINT32_MAX)
    return false;
  *p = (action_peer){h->epoch, c, ++h->ticket[c]};
  h->last[c] = 0;
  h->online[c] = true;
  *s = h->state;
  return true;
}
bool action_disconnect(action_hub *h, action_peer p) {
  if (!connected(h, p))
    return false;
  h->online[p.client] = false;
  return true;
}
bool action_read(const action_hub *h, action_peer p, action_state *s) {
  if (!s || !connected(h, p))
    return false;
  *s = h->state;
  return true;
}
static unsigned find(const action_hub *h, uint32_t id) {
  for (unsigned i = 0; i < h->state.count; i++)
    if (h->registry[i].id == id)
      return i;
  return ACTION_CAP;
}
action_status action_submit(action_hub *h, action_request r) {
  if (!connected(h, r.peer))
    return L03_OFFLINE;
  uint32_t *last = &h->last[r.peer.client];
  if (!r.sequence || r.sequence <= *last)
    return L03_DUPLICATE;
  if (find(h, r.id) == ACTION_CAP)
    return L03_UNKNOWN;
  aq_token token;
  aq_status status =
      aq_submit(&h->queue, (aq_request){r.peer.ticket, r.id, 0, sizeof r},
                (const unsigned char *)&r, &token);
  if (status != AQ_ACCEPTED)
    return status == AQ_BUSY ? L03_BUSY : L03_EXHAUSTED;
  *last = r.sequence;
  return L03_QUEUED;
}
static action_status apply(action_hub *h, action_request r) {
  if (!connected(h, r.peer))
    return L03_OFFLINE;
  if (r.expected != h->state.revision)
    return L03_STALE;
  unsigned i = find(h, r.id);
  if (i == ACTION_CAP)
    return L03_UNKNOWN;
  if (h->state.revision == UINT32_MAX)
    return L03_EXHAUSTED;
  uint32_t current = h->state.values[i], actual = current;
  if (!h->registry[i].reduce(current, r.value, &actual))
    return L03_REFUSED;
  if (actual == current)
    return L03_UNCHANGED;
  h->state.values[i] = actual;
  h->state.revision++;
  return L03_APPLIED;
}
action_status action_step(action_hub *h, action_result *out) {
  if (!h || !out)
    return L03_ERROR;
  aq_job j;
  if (aq_take(&h->queue, &j) != AQ_ACCEPTED)
    return L03_IDLE;
  action_request r;
  for (unsigned i = 0; i < sizeof r; i++)
    ((unsigned char *)&r)[i] = j.data[i];
  if (aq_finish(&h->queue, j.token, sizeof r) != AQ_ACCEPTED ||
      aq_retire(&h->queue, j.token) != AQ_ACCEPTED)
    return L03_ERROR;
  out->request = r;
  out->status = apply(h, r);
  out->state = h->state;
  return out->status;
}
