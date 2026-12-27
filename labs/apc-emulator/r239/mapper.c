#include "mapper.h"
_Static_assert(HC_VERSION == 1 && VERSION224 == 1 && HC_MAX == 25,
               "input contracts");
const spec224 xy_slots[3] = {{"X", 0, 127, 64, CC224, MIDI224},
                             {"Y", 0, 127, 64, CC224, MIDI224},
                             {"Key", 0, 1, 0, BOOL224, GATE224}};
bool xy_bind(xy_mapper *m, const xy_config *c, const hc_port *p) {
  if (!m || !c || !p || !p->online || !p->device || !p->session ||
      c->channel > 15 || c->note > 127 || !c->velocity || c->velocity > 127 ||
      c->button >= 16 || c->contact >= 4 || c->hold > 1 ||
      c->axis[0].cc == c->axis[1].cc)
    return false;
  for (unsigned i = 0; i < 2; i++) {
    const xy_axis *a = &c->axis[i];
    if (a->dead >= 32767 || a->low > a->center || a->center > a->high ||
        a->high > 127 || !a->step || a->step > 127 || a->cc >= 120 ||
        a->invert > 1)
      return false;
  }
  *m = (xy_mapper){*c, p->session, p->device, 1};
  return true;
}
static int clamp(int x, int lo, int hi) {
  return x < lo ? lo : x > hi ? hi : x;
}
static int absolute(const xy_axis *a, int x) {
  int d = x - 32768, negative = d < 0;
  int span = (negative ? 32768 : 32767) - a->dead;
  int mag = (negative ? -d : d) - a->dead;
  if (mag <= 0)
    return a->center;
  int down = negative ^ a->invert;
  int range = down ? a->center - a->low : a->high - a->center;
  int v = (mag * range + span / 2) / span;
  return a->center + (down ? -v : v);
}
result224 xy_apply(xy_mapper *m, bank224 *b, const hc_batch *in, uint32_t order,
                   xy_output *out) {
  if (!m || !b || !in || !out || in->count > HC_MAX || b->spec != xy_slots ||
      b->count != 3)
    return INVALID224;
  if (!m->online)
    return STALE224;
  xy_output tx = {.device = m->device, .session = m->session};
  if (!in->count) {
    *out = tx;
    return OK224;
  }
  tx.frame = in->events[0].frame;
  if (b->stamp.writer &&
      (tx.frame < b->stamp.frame ||
       (tx.frame == b->stamp.frame && order <= b->stamp.order)))
    return ORDER224;
  const xy_config *c = &m->config;
  write224 w[3];
  int v[3];
  for (unsigned i = 0; i < 3; i++) {
    if (get224(b, i, &w[i]) != OK224)
      return INVALID224;
    v[i] = w[i].value;
  }
  bool lost = false;
  for (unsigned n = 0; n < in->count; n++) {
    const hc_event *e = &in->events[n];
    if (e->device != m->device || e->session != m->session)
      return STALE224;
    if (e->frame != tx.frame || lost)
      return INVALID224;
    unsigned i = e->id;
    switch (e->kind) {
    case HC_AXIS:
      if (e->action != HC_VALUE || e->unit != HC_U16 ||
          (unsigned)e->value > 65535)
        return INVALID224;
      if (i < 2)
        v[i] = absolute(&c->axis[i], e->value);
      break;
    case HC_REL:
      if (e->action != HC_DELTA || e->unit != HC_COUNTS)
        return INVALID224;
      if (i < 2) {
        const xy_axis *a = &c->axis[i];
        int delta = clamp(e->value, -127, 127) * a->step;
        v[i] = clamp(v[i] + (a->invert ? -delta : delta), a->low, a->high);
      }
      break;
    case HC_BUTTON:
      if (e->unit != HC_BOOL || (e->action != HC_UP && e->action != HC_DOWN))
        return INVALID224;
      if (i == c->button)
        v[2] = e->action == HC_DOWN;
      break;
    case HC_CONTACT:
      if (e->unit != HC_U16 || (unsigned)e->value > 65535 ||
          (unsigned)e->y > 65535 ||
          (e->action != HC_UP && e->action != HC_DOWN && e->action != HC_MOVE))
        return INVALID224;
      if (i != c->contact)
        break;
      if (e->action != HC_UP) {
        v[0] = absolute(c->axis, e->value);
        v[1] = absolute(c->axis + 1, e->y);
        break;
      }
      if (c->hold)
        break;
      for (unsigned k = 0; k < 2; k++)
        v[k] = c->axis[k].center;
      break;
    case HC_DEVICE:
      if (e->action != HC_LOST || e->unit != HC_BOOL)
        return INVALID224;
      lost = true;
      v[2] = 0;
      for (unsigned k = 0; k < 2; k++)
        v[k] = c->axis[k].center;
      break;
    case HC_GATE:
    case HC_ENCODER:
    case HC_CV:
      break;
    default:
      return INVALID224;
    }
  }
  for (unsigned i = 0; i < 3; i++)
    if (v[i] != w[i].value) {
      w[i].value = v[i];
      tx.midi[tx.count++] = (fw_midi){(i < 2  ? 0xb0
                                       : v[i] ? 0x90
                                              : 0x80) |
                                          c->channel,
                                      i < 2 ? c->axis[i].cc : c->note,
                                      i < 2  ? v[i]
                                      : v[i] ? c->velocity
                                             : 0};
    }
  if (tx.count) {
    result224 rc = set224(b, (stamp224){tx.frame, order, m->device}, w, 3);
    if (rc != OK224)
      return rc;
  }
  if (lost)
    m->online = 0;
  *out = tx;
  return OK224;
}
