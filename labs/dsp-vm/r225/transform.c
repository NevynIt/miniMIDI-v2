#include "transform.h"
_Static_assert(FW_VERSION == 1 && FW_FRAMES == 32 && MC_VERSION == 1 &&
                   MC_EVENTS == 16 && MM_MEMORY_VERSION == 1,
               "ABI");
static bool send(mc_window *o, unsigned cable, unsigned status, unsigned a,
                 unsigned b) {
  if (o->count == MC_EVENTS)
    return false;
  o->event[o->count++] = (mc_event){cable, {status, a, b}};
  return true;
}
static result225 release(transform225 *t, state225 *s, unsigned i,
                         unsigned velocity) {
  held225 *h = s->notes + i;
  for (unsigned j = 0; j < h->n; j++)
    if (!send(t->out + h->dest, h->dest, 128 + h->dest, h->pitch[j], velocity))
      return FULL225;
  --s->used;
  for (; i < s->used; i++)
    for (unsigned j = 0; j < sizeof(held225); j++)
      ((unsigned char *)(s->notes + i))[j] =
          ((unsigned char *)(s->notes + i + 1))[j];
  return OK225;
}
static result225 event(transform225 *t, state225 *s, unsigned input,
                       mc_event e) {
  fw_midi m = e.data;
  unsigned kind = m.status & 240, channel = m.status & 15;
  rule225 *r = &t->rule;
  if (e.cable > 15 || m.a > 127 || m.b > 127 || kind < 128 ||
      ((kind == 192 || kind == 208) && m.b) ||
      (kind == 240 &&
       (m.status < 248 || m.status == 249 || m.status == 253 || m.a || m.b)))
    return INVALID225;
  if (kind == 128 || (kind == 144 && !m.b)) {
    for (unsigned i = 0; i < s->used; i++) {
      held225 *h = s->notes + i;
      if (h->input == input && h->cable == e.cable && h->channel == channel &&
          h->key == m.a)
        return release(t, s, i, m.b);
    }
    return OK225;
  }
  if (kind == 144) {
    if (s->used == HELD225)
      return NOTES225;
    unsigned d = m.a >= r->split;
    held225 *h = s->notes + s->used++;
    h->input = input;
    h->cable = e.cable;
    h->channel = channel;
    h->key = m.a;
    h->dest = d;
    h->n = 0;
    int root = m.a + r->transpose;
    if (root < 0 || root > 127)
      return OK225;
    if (r->scale) {
      unsigned pc = (unsigned)root;
      for (unsigned i = 0; i < 10 && pc >= 12; i++)
        pc -= 12;
      for (unsigned i = 0; i < 12 && !(r->scale >> pc & 1); i++) {
        --root;
        pc = pc ? pc - 1 : 11;
      }
    }
    if (root < 0)
      return OK225;
    for (unsigned j = 0; j <= r->extra; j++) {
      int k = root + (j ? r->interval[j - 1] : 0);
      if (k < 0 || k > 127)
        continue;
      if (!send(t->out + d, d, 144 + d, k, m.b))
        return FULL225;
      h->pitch[h->n++] = k;
    }
    return OK225;
  }
  if (kind == 176) {
    if (m.a == r->cc_in) {
      m.a = r->cc_out;
      if (r->invert)
        m.b = 127 - m.b;
      s->value = m.b;
      t->mapped = 1;
    }
    if (m.a == 64)
      s->pedal = m.b;
  }
  // Remaining channel messages follow both split destinations.
  for (unsigned d = 0; d < 2; d++)
    if (!send(t->out + d, d, kind == 240 ? m.status : kind + d, m.a, m.b))
      return FULL225;
  return OK225;
}
static result225 transform(transform225 *t, const fw_block *b) {
  rule225 *r = &t->rule;
  if (!b || b->count || b->clock.first % 32 ||
      b->clock.first > UINT64_MAX - 32 || b->clock.rate != 48000 ||
      b->clock.frames != 32 || r->scale > 4095 || r->split > 128 ||
      r->extra > 2 || r->cc_in > 127 || r->cc_out > 127 || t->detach > 3)
    return INVALID225;
  state225 *s = &t->state[t->current ^ 1];
  if (t->detach && (t->in[0] || t->in[1]))
    return INVALID225;
  for (unsigned j = 0; j < sizeof(*s); j++)
    ((unsigned char *)s)[j] = ((unsigned char *)&t->state[t->current])[j];
  for (unsigned i = 0; i < s->used;) {
    if (t->detach >> s->notes[i].input & 1) {
      if (t->out[s->notes[i].dest].count + s->notes[i].n > MC_EVENTS)
        return OK225;
      if (release(t, s, i, 0))
        return FULL225;
    } else
      i++;
  }
  for (unsigned i = 0; i < 2; i++) {
    const mc_window *w = t->in[i];
    if (!w)
      continue;
    if (w->count > MC_EVENTS || w->clock.first != b->clock.first ||
        w->clock.rate != 48000 || w->clock.frames != 32)
      return INVALID225;
    for (unsigned j = 0; j < w->count; j++) {
      result225 rc = event(t, s, i, w->event[j]);
      if (rc)
        return rc;
    }
  }
  return OK225;
}
uint32_t pb225(void *ctx, const fw_block *b) {
  transform225 *t = ctx;
  if (!t)
    return 0;
  t->out[0].count = t->out[1].count = 0;
  t->mapped = 0;
  t->result = transform(t, b);
  if (t->result) {
    t->out[0].count = t->out[1].count = 0;
    return 0;
  }
  for (unsigned i = 0; i < 2; i++) {
    t->out[i].clock.first = b->clock.first;
    t->out[i].clock.rate = 48000;
    t->out[i].clock.frames = 32;
  }
  t->current ^= 1;
  if (t->detach) {
    state225 *s = t->state + t->current;
    unsigned i = 0;
    while (i < s->used && !(t->detach >> s->notes[i].input & 1))
      i++;
    if (i == s->used)
      t->detach = 0;
  }
  if (t->mapped && t->control)
    t->control->pcm[0] = t->state[t->current].value;
  return 32;
}
#if UINTPTR_MAX == UINT32_MAX
_Static_assert(sizeof(transform225) == 496, "Arm context");
#endif
