#include "apc.h"
_Static_assert(MC_VERSION == 1 && ACTION_VERSION == 1 && ACTION_CAP == 8 &&
                   MC_EVENTS >= APC_BUDGET,
               "contract");
static unsigned bit(const uint8_t *map, unsigned n) {
  return (map[n / 8] >> (n % 8)) & 1;
}
static void mark(uint8_t *map, unsigned n, unsigned set) {
  if (set)
    map[n / 8] |= 1u << (n % 8);
  else
    map[n / 8] &= ~(1u << (n % 8));
}
void apc_repaint(apc_surface *a) {
  for (unsigned i = 0; i < APC_LIGHTS; i++)
    a->sent[i] = 0xffff;
  a->next = 0;
}
void apc_open(apc_surface *a, mc_session session, action_peer peer) {
  *a = (apc_surface){.session = session, .peer = peer};
  apc_repaint(a);
}
static void enqueue(apc_surface *a, apc_kind kind, unsigned i, int delta) {
  if (a->count == APC_PENDING) {
    a->dropped++;
    return;
  }
  a->fifo[(a->head + a->count++) % APC_PENDING] =
      (apc_edit){kind, i, bit(a->down, 98), delta};
}
static void panel(apc_surface *a, fw_midi m) {
  unsigned n = m.a;
  if (m.status == 176 && n >= 48 && n < 56) {
    int v = m.b < 64 ? m.b : (int)m.b - 128;
    if (v && v >= -3 && v <= 3)
      enqueue(a, APC_LEVEL, n - 48, v);
    return;
  }
  if (m.status != 128 && m.status != 144)
    return;
  if (m.status == 128 || !m.b) {
    mark(a->down, n, 0);
    return;
  }
  // R20 panel contacts use 127. Never interpret steady/flash mono feedback.
  if (m.b != 127 || bit(a->down, n))
    return;
  mark(a->down, n, 1);
  if (n < 40)
    enqueue(a, APC_ROUTE, (4 - n / 8) * 8 + n % 8, 0);
  else if (n >= 64 && n < 72)
    enqueue(a, APC_TRACK, n - 64, 0);
  else if (n >= 82 && n <= 86)
    enqueue(a, APC_ROW, n - 82, 0);
  else if (n == 81 || n == 91 || n == 93)
    enqueue(a, APC_TRANSPORT, n, 0);
}
mc_result apc_receive(apc_surface *a, mc_link *link, mc_window *music) {
  mc_window w;
  music->count = 0;
  mc_result rc = mc_get_midi(link, a->session, MC_RX, &w);
  if (rc != MC_OK)
    return rc;
  music->clock = w.clock;
  for (unsigned i = 0; i < w.count; i++) {
    mc_event e = w.event[i];
    fw_midi m = e.data;
    if (e.cable == 1) {
      panel(a, m);
      continue;
    }
    if (e.cable != 0)
      continue;
    if (m.status == 176 && m.a == 64)
      a->pedal = m.b >= 64;
    else if (m.status == 144 || m.status == 128)
      mark(a->keys, m.a, m.status == 144 && m.b);
    else
      continue;
    music->event[music->count++] = e;
  }
  return MC_OK;
}
void apc_release(apc_surface *a, fw_clock c, mc_window *music) {
  music->clock = c;
  music->count = 0;
  if (a->pedal) {
    music->event[music->count++] = (mc_event){0, {176, 64, 0}};
    a->pedal = 0;
  }
  for (unsigned n = 0; n < 128 && music->count < MC_EVENTS; n++)
    if (bit(a->keys, n)) {
      music->event[music->count++] = (mc_event){0, {128, n, 0}};
      mark(a->keys, n, 0);
    }
}
// Requests are derived from the latest committed owner snapshot, one at a time.
static unsigned change(apc_edit e, const action_state *s, uint32_t *value) {
  unsigned n = e.index, k = 7;
  uint32_t v = s->values[7];
  switch (e.kind) {
  case APC_ROUTE: {
    k = n / 8;
    unsigned b = 1u << (n % 8);
    v = e.shift ? b : s->values[k] ^ b;
    break;
  }
  case APC_ROW:
    k = n;
    v = e.shift || s->values[k] == 255 ? 0 : 255;
    break;
  case APC_LEVEL: {
    k = 5 + n / 4;
    unsigned shift = 8 * (n % 4);
    v = s->values[k];
    int x = (int)((v >> shift) & 127) + e.delta * (e.shift ? 1 : 3);
    unsigned next = x < 0 ? 0 : x > 127 ? 127 : (unsigned)x;
    v = (v & ~(255u << shift)) | (next << shift);
    break;
  }
  case APC_TRACK:
    v ^= 1u << n;
    break;
  case APC_TRANSPORT:
    if (n == 81)
      v = (v & ~0x300u) | (e.shift ? 0x400u : 0);
    else if (n == 91)
      v = (v & 0x100u) ? v & ~0x300u : (v & ~0x400u) | 0x100u;
    else if (!(v & 0x400u))
      v ^= 0x200u;
    break;
  }
  *value = v;
  return k;
}
action_status apc_dispatch(apc_surface *a, action_hub *hub) {
  if (a->waiting)
    return L03_BUSY;
  if (!a->count)
    return L03_IDLE;
  if (a->sequence == UINT32_MAX)
    return L03_EXHAUSTED;
  action_state state;
  if (!action_read(hub, a->peer, &state))
    return L03_OFFLINE;
  if (state.count != 8)
    return L03_UNKNOWN;
  uint32_t value;
  unsigned idx = change(a->fifo[a->head], &state, &value);
  action_request q = {a->peer, a->sequence + 1, state.revision, APC_BASE + idx,
                      value};
  action_status r = action_submit(hub, q);
  if (r == L03_QUEUED) {
    a->head = (a->head + 1) % APC_PENDING;
    --a->count;
    a->waiting = ++a->sequence;
  }
  return r;
}
bool apc_reply(apc_surface *a, const action_result *result) {
  const action_request *q = &result->request;
  if (!a->waiting || q->sequence != a->waiting ||
      q->peer.client != a->peer.client || q->peer.epoch != a->peer.epoch ||
      q->peer.ticket != a->peer.ticket || result->status < L03_APPLIED ||
      result->status > L03_REFUSED)
    return false;
  a->waiting = 0;
  return true;
}
// R157 top-left ordering and rotating cache. Only commit after MC_TX accepts.
static unsigned note(unsigned i) {
  return i < 40    ? (4 - i / 8) * 8 + i % 8
         : i < 48  ? 64 + i - 40
         : i < 53  ? 82 + i - 48
         : i == 53 ? 91
                   : 93;
}
static uint16_t lamp(const action_state *s, unsigned i) {
  uint32_t flags = s->values[7];
  if (i < 40) {
    static const uint8_t palette[] = {5, 9, 13, 21, 37};
    unsigned row = i / 8;
    return 0x9600u | ((s->values[row] >> (i % 8)) & 1 ? palette[row] : 0);
  }
  if (i < 48)
    return 0x9000u | ((flags >> (i - 40)) & 1);
  if (i < 53)
    return 0x9000u | (s->values[i - 48] != 0);
  if (flags & 0x400)
    return 0x9002;
  return 0x9000u | ((flags >> (8 + i - 53)) & 1);
}
mc_result apc_feedback(apc_surface *a, const action_hub *hub, mc_link *link,
                       fw_clock c) {
  action_state state;
  if (!action_read(hub, a->peer, &state))
    return MC_DOWN;
  if (state.count != 8)
    return MC_INVALID;
  mc_window w = {.clock = c};
  uint8_t indexes[APC_BUDGET];
  unsigned next = a->next;
  for (unsigned scanned = 0; scanned < APC_LIGHTS && w.count < APC_BUDGET;
       scanned++) {
    unsigned i = next;
    next = (next + 1) % APC_LIGHTS;
    uint16_t color = lamp(&state, i);
    if (a->sent[i] == color)
      continue;
    indexes[w.count] = i;
    w.event[w.count++] = (mc_event){1, {color >> 8, note(i), color & 255}};
  }
  if (!w.count)
    return MC_EMPTY;
  mc_result r = mc_put_midi(link, a->session, MC_TX, &w);
  if (r == MC_OK) {
    for (unsigned i = 0; i < w.count; i++)
      a->sent[indexes[i]] = lamp(&state, indexes[i]);
    a->next = next;
  }
  return r;
}
