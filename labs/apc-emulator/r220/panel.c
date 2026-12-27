#include "panel.h"

panel_result panel_open(panel_state *p, uint16_t device, uint32_t session,
                        uint8_t modifier, uint32_t hold_frames) {
  if (!p || !device || modifier >= 16 || !hold_frames)
    return PANEL_INVALID;
  if (p->online || session <= p->session)
    return PANEL_STALE;
  *p = (panel_state){.device = device,
                     .session = session,
                     .modifier = modifier,
                     .threshold = hold_frames,
                     .online = 1};
  return PANEL_OK;
}
static panel_result validate(const panel_state *p, const hc_batch *in,
                             uint64_t through) {
  if (!p->online)
    return PANEL_STALE;
  if (in->count > HC_MAX)
    return PANEL_INVALID;
  uint64_t t = p->through;
  if (through < t)
    return PANEL_TIME;
  unsigned down = p->down;
  for (unsigned i = 0; i < in->count; i++) {
    const hc_event *e = &in->events[i];
    if (e->session != p->session || e->device != p->device)
      return PANEL_STALE;
    if (e->frame < t || e->frame > through)
      return PANEL_TIME;
    t = e->frame;
    switch (e->kind) {
    case HC_BUTTON: {
      if (e->id >= 16 || e->unit != HC_BOOL ||
          (e->action != HC_UP && e->action != HC_DOWN) ||
          (e->synthetic && e->action != HC_UP))
        return PANEL_INVALID;
      unsigned bit = 1u << e->id;
      if (!!(down & bit) == (e->action == HC_DOWN))
        return PANEL_EDGE;
      down ^= bit;
      break;
    }
    case HC_ENCODER:
      if (e->action != HC_DELTA || e->unit != HC_TICKS || !e->value)
        return PANEL_INVALID;
      break;
    case HC_DEVICE:
      if (e->action != HC_LOST || down || i + 1 != in->count)
        return PANEL_EDGE;
      break;
    case HC_REL:
    case HC_AXIS:
    case HC_CONTACT:
    case HC_GATE:
    case HC_CV:
      break;
    default:
      return PANEL_INVALID;
    }
  }
  return PANEL_OK;
}
static void emit(panel_output *out, uint64_t t, const panel_press *key,
                 panel_kind kind, int32_t delta) {
  out->actions[out->count++] = (panel_action){
      t, delta, kind, key->id, key->page, key->focus, key->shift};
}
static void expire(panel_state *p, uint64_t t, panel_output *out) {
  // Stable press order also orders deadlines because the threshold is fixed.
  for (unsigned i = 0; i < p->count; i++) {
    panel_press *k = &p->keys[i];
    if (t - k->pressed < p->threshold)
      break;
    if (!k->held) {
      k->held = 1;
      emit(out, k->pressed + p->threshold, k, PANEL_HOLD, 0);
    }
  }
}
panel_result panel_rr(panel_state *p, const hc_batch *in, uint64_t through,
                      uint8_t page, uint8_t focus, panel_output *out) {
  if (!out)
    return PANEL_INVALID;
  out->count = 0;
  if (!p || !in)
    return PANEL_INVALID;
  panel_result rc = validate(p, in, through);
  if (rc)
    return rc;
  out->session = p->session;
  out->device = p->device;
  // R210 retirement is one batch of synthetic releases and a final loss.
  const int retiring = in->count && in->events[in->count - 1].kind == HC_DEVICE;
  for (unsigned i = 0; i < in->count; i++) {
    const hc_event *e = &in->events[i];
    if (!retiring || !e->synthetic)
      expire(p, e->frame, out);
    panel_press key = {
        e->frame, e->id, page, focus, (p->down >> p->modifier) & 1, 0};
    if (e->kind == HC_DEVICE) {
      p->online = 0;
      emit(out, e->frame, &key, PANEL_LOST, 0);
    } else if (e->kind == HC_ENCODER) {
      emit(out, e->frame, &key, PANEL_TURN, e->value);
    } else if (e->kind == HC_BUTTON) {
      p->down ^= 1u << e->id;
      if (e->id == p->modifier)
        continue;
      if (e->action == HC_DOWN)
        p->keys[p->count++] = key;
      else {
        unsigned j = 0;
        while (j < p->count && p->keys[j].id != e->id)
          j++;
        // The full-batch edge check guarantees this key exists.
        panel_press *k = &p->keys[j];
        emit(out, e->frame, k,
             e->synthetic ? PANEL_CANCEL
             : k->held    ? PANEL_END
                          : PANEL_TAP,
             0);
        --p->count;
        for (; j < p->count; j++)
          p->keys[j] = p->keys[j + 1];
      }
    }
  }
  expire(p, through, out);
  p->through = through;
  return PANEL_OK;
}
