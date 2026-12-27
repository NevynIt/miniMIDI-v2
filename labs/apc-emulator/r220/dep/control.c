#include "control.h"
hc_result hc_attach(hc_port *p, uint16_t device, uint32_t session,
                    uint32_t rate) {
  if (p->online)
    return HC_BUSY;
  if (!device || !rate)
    return HC_INVALID;
  if (session <= p->session)
    return HC_STALE;
  p->device = device;
  p->rate = rate;
  p->session = session;
  p->online = 1;
  p->buttons = p->gates = p->touches = 0;
  return HC_OK;
}
static hc_result check(const hc_port *p, const fw_clock *c, uint32_t session,
                       uint8_t offset) {
  if (!p->online || session != p->session)
    return HC_STALE;
  if (c->frames != FW_FRAMES || c->rate != p->rate || offset >= FW_FRAMES ||
      c->first % FW_FRAMES || c->first > UINT64_MAX - FW_FRAMES ||
      c->first + offset < p->last)
    return HC_TIME;
  return HC_OK;
}
static hc_event *emit(const hc_port *p, hc_batch *out, unsigned kind,
                      unsigned id, unsigned action, unsigned unit, int32_t x,
                      int32_t y) {
  hc_event *e = &out->events[out->count++];
  *e = (hc_event){p->last, p->session, p->device, kind, id, action, unit,
                  0,       0,          x,         y,    x,  0};
  return e;
}
static void edge(hc_port *p, hc_batch *o, unsigned kind, unsigned id,
                 unsigned down) {
  unsigned bit = 1u << id;
  unsigned held = kind == HC_GATE ? p->gates : p->buttons;
  if (!!(held & bit) == down)
    return;
  if (kind == HC_GATE)
    p->gates ^= bit;
  else
    p->buttons ^= bit;
  emit(p, o, kind, id, down ? HC_DOWN : HC_UP, HC_BOOL, down, 0);
}
static void retire(hc_port *p, hc_batch *o) {
  for (unsigned i = 0; i < 16; i++)
    edge(p, o, HC_BUTTON, i, 0);
  for (unsigned i = 0; i < 4; i++)
    edge(p, o, HC_GATE, i, 0);
  for (unsigned i = 0; i < 4; i++)
    if (p->touches >> i & 1)
      emit(p, o, HC_CONTACT, i, HC_UP, HC_U16, p->x[i], p->y[i]);
  for (unsigned i = 0; i < o->count; i++)
    o->events[i].synthetic = 1;
  p->touches = p->online = 0;
  emit(p, o, HC_DEVICE, 0, HC_LOST, HC_BOOL, 0, 0);
}
hc_result hc_input(hc_port *p, const fw_clock *c, hc_report r,
                   const hc_cal *cal, hc_batch *o) {
  o->count = 0;
  hc_result rc = check(p, c, r.session, r.offset);
  if (rc)
    return rc;
  unsigned id = r.id;
  switch (r.kind) {
  case HC_BUTTON:
  case HC_GATE:
    if (id >= (r.kind == HC_GATE ? 4u : 16u) || (unsigned)r.x > 1)
      return HC_INVALID;
    break;
  case HC_REL:
  case HC_ENCODER:
    break;
  case HC_AXIS:
    if ((unsigned)r.x > 65535)
      return HC_INVALID;
    break;
  case HC_CONTACT:
    if (id >= 4 || r.touching > 1 || (unsigned)r.x > 65535 ||
        (unsigned)r.y > 65535)
      return HC_INVALID;
    break;
  case HC_CV:
    if ((unsigned)r.x > 65535 ||
        (cal && (!cal->revision || cal->lo >= cal->hi)))
      return HC_INVALID;
    break;
  case HC_DEVICE:
    break;
  default:
    return HC_INVALID;
  }
  p->last = c->first + r.offset;
  switch (r.kind) {
  case HC_BUTTON:
  case HC_GATE:
    edge(p, o, r.kind, id, r.x);
    break;
  case HC_ENCODER:
  case HC_REL:
    if (r.x)
      emit(p, o, r.kind, id, HC_DELTA, r.kind == HC_REL ? HC_COUNTS : HC_TICKS,
           r.x, 0);
    break;
  case HC_AXIS:
    emit(p, o, r.kind, id, HC_VALUE, HC_U16, r.x, 0);
    break;
  case HC_CONTACT: {
    unsigned bit = 1u << id;
    int held = !!(p->touches & bit);
    if (!held && !r.touching)
      break;
    if (r.touching)
      p->touches |= bit;
    else
      p->touches &= ~bit;
    p->x[id] = r.x;
    p->y[id] = r.y;
    emit(p, o, r.kind, id,
         !r.touching ? HC_UP
         : held      ? HC_MOVE
                     : HC_DOWN,
         HC_U16, r.x, r.y);
    break;
  }
  case HC_CV: {
    hc_event *e =
        emit(p, o, r.kind, id, HC_VALUE, cal ? HC_UV : HC_ADC, r.x, 0);
    if (cal) {
      int32_t x = r.x < cal->lo ? cal->lo : r.x > cal->hi ? cal->hi : r.x;
      e->clipped = x != r.x;
      e->calibration = cal->revision;
      e->value = cal->uv_lo + ((int64_t)cal->uv_hi - cal->uv_lo) *
                                  (x - cal->lo) / (cal->hi - cal->lo);
    }
    break;
  }
  case HC_DEVICE:
    retire(p, o);
    break;
  }
  return HC_OK;
}

/* R162 sample filter, expanded to a 16-key bank, no player actions. */
hc_result hc_buttons(hc_port *p, hc_bank *b, const fw_clock *c,
                     uint32_t session, uint8_t offset, uint16_t pressed,
                     hc_batch *o) {
  o->count = 0;
  hc_result rc = check(p, c, session, offset);
  if (rc)
    return rc;
  p->last = c->first + offset;
  uint32_t wait = c->rate / 100 + (c->rate % 100 != 0);
  if (b->session != session) {
    b->session = session;
    b->raw = pressed;
    b->armed = 0;
    b->changed[0] = p->last;
  }
  if (!b->armed) {
    if (pressed || b->raw)
      b->changed[0] = p->last;
    b->raw = pressed;
    b->armed = !pressed && p->last - b->changed[0] >= wait;
    return HC_OK;
  }
  for (unsigned i = 0; i < 16; i++) {
    unsigned bit = 1u << i;
    if ((b->raw ^ pressed) & bit)
      b->changed[i] = p->last;
    if (p->last - b->changed[i] >= wait)
      edge(p, o, HC_BUTTON, i, !!(pressed & bit));
  }
  b->raw = pressed;
  return HC_OK;
}
hc_result hc_quadrature(hc_port *p, hc_encoder *q, const fw_clock *c,
                        hc_report r, hc_batch *o) {
  static const int8_t delta[] = {0, 1, -1, 0,  -1, 0,  0, 1,
                                 1, 0, 0,  -1, 0,  -1, 1, 0};
  o->count = 0;
  hc_result rc = check(p, c, r.session, r.offset);
  if (rc)
    return rc;
  if (r.kind != HC_ENCODER || (unsigned)r.x > 3 ||
      (q->initialized && q->session == r.session && q->id != r.id))
    return HC_INVALID;
  p->last = c->first + r.offset;
  if (!q->initialized || q->session != r.session) {
    *q = (hc_encoder){r.session, r.x, 1, r.id, 0};
    return HC_OK;
  }
  if ((q->ab ^ r.x) == 3)
    q->sum = 0; /* ambiguous jump, start a new detent */
  else
    q->sum += delta[4 * q->ab + r.x];
  q->ab = r.x;
  if (q->sum == 4 || q->sum == -4) {
    emit(p, o, HC_ENCODER, r.id, HC_DELTA, HC_TICKS, q->sum / 4, 0);
    q->sum = 0;
  }
  return HC_OK;
}

hc_result hc_axis(hc_port *p, const fw_clock *c, hc_report r, int32_t low,
                  int32_t high, hc_batch *o) {
  o->count = 0;
  if (r.kind != HC_AXIS || low >= high)
    return HC_INVALID;
  int32_t raw = r.x;
  int32_t x = raw < low ? low : raw > high ? high : raw;
  r.x = (int32_t)(((int64_t)x - low) * 65535 / ((int64_t)high - low));
  hc_result rc = hc_input(p, c, r, 0, o);
  if (!rc) {
    o->events[0].raw = raw;
    o->events[0].clipped = x != raw;
  }
  return rc;
}
