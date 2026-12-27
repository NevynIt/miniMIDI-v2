#include "mapping.h"
_Static_assert(HC_VERSION == 1 && VERSION224 == 1 && ACTION_VERSION == 1 && FW_FRAMES == 32,
               "provider mismatch");
static bool axis(const hc_event *e) {
  return e && e->device && e->session && e->kind == HC_AXIS && e->action == HC_VALUE &&
         e->unit == HC_U16 && !e->synthetic && (uint32_t)e->value <= 65535;
}
static bool valid(binding260 t, const bank224 *b, write224 *w) {
  if (!t.device || !b || t.schema != b->schema || get224(b, t.slot, w) != OK224 || t.type != w->type ||
      t.unit != w->unit)
    return false;
  const spec224 *s = b->spec + t.slot;
  return s->low <= t.lo && t.lo < t.hi && t.hi <= s->high;
}
map_status260 recall260(mapping260 *m, binding260 t, const bank224 *b, uint32_t session) {
  write224 w;
  if (!m || !session || !valid(t, b, &w)) return INVALID260;
  *m = (mapping260){.saved = t, .session = session, .actual = w.value, .previous = w.value};
  return LEARNED260;
}
static int scaled(binding260 t, const hc_event *e) {
  return t.lo + (int)(((uint32_t)e->value * (t.hi - t.lo) + 32767u) / 65535u);
}
map_status260 learn260(mapping260 *m, const hc_event *e, const bank224 *b, binding260 t) {
  if (!axis(e)) return INVALID260;
  t.device = e->device;
  t.id = e->id;
  map_status260 status = recall260(m, t, b, e->session);
  if (status == LEARNED260) m->previous = scaled(t, e);
  return status;
}
map_status260 move260(mapping260 *m, const hc_event *e, bank224 *b, uint32_t order, uint32_t writer) {
  write224 w;
  if (!m || !writer || !axis(e) || e->session != m->session || e->device != m->saved.device ||
      e->id != m->saved.id || !valid(m->saved, b, &w))
    return INVALID260;
  if (b->stamp.writer &&
      (e->frame < b->stamp.frame || (e->frame == b->stamp.frame && order <= b->stamp.order)))
    return ORDER260;
  binding260 t = m->saved;
  int v = scaled(t, e);
  // A peer edit re-arms pickup. Crossing lands on the live value first.
  if (m->actual != w.value) {
    m->picked = false;
    m->previous = w.value;
  }
  m->actual = w.value;
  int target = w.value < t.lo ? t.lo : w.value > t.hi ? t.hi : w.value;
  int prev = m->previous;
  m->previous = v;
  if (!m->picked) {
    if (v != target && (prev == w.value || (v < target) == (prev < target))) return WAIT260;
    m->picked = true;
    return FOLLOW260;
  }
  if (w.value == v) return FOLLOW260;
  w.value = v;
  if (set224(b, (stamp224){e->frame, order, writer}, &w, 1) != OK224) return INVALID260;
  m->actual = w.value;
  return APPLIED260;
}
bool start260(macro260 *m, const action_hub *h, action_peer p, const item260 *items, unsigned n) {
  action_state s;
  if (!m || m->pending || m->index < m->count || !items || !n || n > MACRO260_CAP ||
      !action_read(h, p, &s))
    return false;
  for (unsigned i = 0; i < n; ++i)
    if (!items[i].id) return false;
  for (unsigned i = 0; i < n; ++i)
    m->items[i] = items[i];
  m->count = n;
  m->index = 0;
  m->peer = p;
  m->revision = s.revision;
  return true;
}
action_status submit260(macro260 *m, action_hub *h) {
  if (!m || !h) return L03_ERROR;
  if (m->pending) return L03_BUSY;
  if (m->index >= m->count) return L03_IDLE;
  if (m->sequence == UINT32_MAX) {
    m->count = m->index;
    return L03_EXHAUSTED;
  }
  item260 x = m->items[m->index];
  action_status s =
      action_submit(h, (action_request){m->peer, m->sequence + 1, m->revision, x.id, x.value});
  if (s == L03_QUEUED) {
    ++m->sequence;
    m->pending = true;
  } else if (s != L03_BUSY)
    m->count = m->index;
  return s;
}
bool feedback260(macro260 *m, const action_result *r) {
  if (!m || !m->pending || !r) return false;
  action_request q = r->request;
  if (q.peer.epoch != m->peer.epoch || q.peer.ticket != m->peer.ticket ||
      q.peer.client != m->peer.client || q.sequence != m->sequence || q.id != m->items[m->index].id ||
      q.value != m->items[m->index].value || q.expected != m->revision)
    return false;
  if (r->status != L03_APPLIED && r->status != L03_UNCHANGED && r->status != L03_STALE &&
      r->status != L03_REFUSED && r->status != L03_OFFLINE && r->status != L03_EXHAUSTED &&
      r->status != L03_UNKNOWN)
    return false;
  m->pending = false;
  if (r->status == L03_APPLIED || r->status == L03_UNCHANGED) {
    m->revision = r->state.revision;
    ++m->index;
  } else
    m->count = m->index;
  return true;
}
