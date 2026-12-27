#include "rack.h"
_Static_assert(FW_FRAMES == 32 && FW_VERSION == 1 && MM_MEMORY_VERSION == 1,
               "ABI");
bool activate249(rack249 *r, unsigned mask) {
  if (!r || mask > 3)
    return false;
  for (unsigned l = 0; l < 2; l++)
    if ((mask >> l & 1) && (!r->layers[l].run || !r->layers[l].state))
      return false;
  for (unsigned i = 0; i < r->used; i++)
    if (!(mask >> r->notes[i].layer & 1))
      r->notes[i].tail = 1;
  r->mask = mask;
  return true;
}
static void retire(rack249 *r, unsigned i) {
  --r->used;
  for (; i < r->used; i++)
    r->notes[i] = r->notes[i + 1];
}
static unsigned allocate(rack249 *r) {
  if (r->used == R249_CAP) {
    unsigned i = 0;
    while (i < R249_CAP && !r->notes[i].tail)
      i++;
    if (i == R249_CAP)
      i = 0;
    unsigned slot = r->notes[i].slot;
    retire(r, i);
    r->steals++;
    return slot;
  }
  unsigned slots = 0;
  for (unsigned i = 0; i < r->used; i++)
    slots |= 1u << r->notes[i].slot;
  for (unsigned i = 0; i < R249_CAP; i++)
    if (!(slots >> i & 1))
      return i;
  return 0;
}
static void apply(rack249 *r, fw_midi m) {
  unsigned k = m.status & 240;
  uint16_t *pending = r->pending + m.a;
  if (k == 176) {
    r->pedal = m.b >= 64;
    if (!r->pedal)
      for (unsigned i = 0; i < r->used; i++)
        if (!r->notes[i].position)
          r->notes[i].tail = 1;
  } else if (k == 144 && m.b) {
    ++*pending;
    for (unsigned l = 0; l < 2; l++)
      if (r->mask >> l & 1) {
        unsigned slot = allocate(r);
        r->notes[r->used++] = (note249){*pending, slot, l, m.a, m.b, 1, 0};
      }
  } else if (*pending) {
    --*pending;
    for (unsigned i = 0; i < r->used; i++) {
      note249 *n = r->notes + i;
      if (n->key == m.a && n->position && !--n->position && !r->pedal)
        n->tail = 1;
    }
  }
}
uint32_t play249(rack249 *r, const fw_block *b, int16_t *out) {
  if (!r || !out || !b || b->clock.frames != 32 || b->clock.rate != 48000 ||
      b->count > R249_EVENTS || (b->count && !b->events))
    return 0;
  for (unsigned i = 0; i < b->count; i++) {
    fw_midi m = b->events[i];
    unsigned k = m.status & 240;
    if (m.a > 127 || m.b > 127 ||
        (k != 128 && k != 144 && !(k == 176 && m.a == 64)))
      return 0;
    if (k == 144 && m.b && r->pending[m.a] > 65535 - R249_EVENTS)
      return 0;
  }
  for (unsigned i = 0; i < b->count; i++)
    apply(r, b->events[i]);
  int32_t sum[32];
  for (unsigned j = 0; j < 32; j++)
    sum[j] = 0;
  for (unsigned i = 0; i < r->used;) {
    note249 *n = r->notes + i;
    layer249 l = r->layers[n->layer];
    if (!l.run(l.state, n, sum))
      retire(r, i);
    else {
      n->fresh = 0;
      i++;
    }
  }
  for (unsigned i = 0; i < 32; i++)
    out[i] = sum[i] > 32767 ? 32767 : sum[i] < -32768 ? -32768 : sum[i];
  return 32;
}
uint32_t pb249(void *state, const fw_block *block) {
  pb249_state *s = state;
  return s ? play249(&s->rack, block, s->output) : 0;
}
#if UINTPTR_MAX == UINT32_MAX
_Static_assert(sizeof(rack249) == 328 && sizeof(pb249_state) == 332,
               "rack size");
#endif
