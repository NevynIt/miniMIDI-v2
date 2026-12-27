#include "catalog.h"
_Static_assert(FW_VERSION == 1 && FW_FRAMES == 32, "R204 v1");
static int same(ticket263 a, ticket263 b) {
  return a.id && a.id == b.id && a.serial == b.serial &&
         a.generation == b.generation;
}
static void clear(catalog263 *c) {
  c->candidate = 0;
  c->pending = (binding263){0};
}
result263 mount263(catalog263 *c, const item263 *items, uint32_t count,
                   uint32_t generation) {
  if (!c || (!items && count) || !generation)
    return INVALID263;
  if (generation <= c->generation)
    return STALE263;
  if (count > CAP263)
    return FULL263;
  for (unsigned i = 0; i < count; i++) {
    const item263 *x = &items[i];
    if (!x->id || !x->parts || x->parts > PARTS263 || !x->name[0] ||
        x->name[31] || x->program > 127 || x->bank > 16383 ||
        x->format < MMI263 || x->format > PCM263 ||
        ((x->format == MODULE263) != !!x->module))
      return INVALID263;
    for (unsigned j = 0; j < i; j++) {
      const item263 *y = &items[j];
      if (x->id == y->id || (x->bank == y->bank && x->program == y->program))
        return INVALID263;
    }
  }
  clear(c);
  c->generation = generation;
  c->items = items;
  c->count = count;
  c->serial = 0;
  return OK263;
}
const item263 *find263(const catalog263 *c, uint32_t id) {
  if (c)
    for (unsigned i = 0; i < c->count; i++)
      if (c->items[i].id == id)
        return c->items + i;
  return 0;
}
static result263 stage(catalog263 *c, const item263 *x) {
  clear(c);
  if (!x)
    return MISSING263;
  if (c->serial == UINT32_MAX)
    return EXHAUSTED263;
  c->candidate = x;
  c->pending.ticket = (ticket263){c->generation, ++c->serial, x->id};
  c->pending.module = x->module;
  c->pending.format = x->format;
  return OK263;
}
result263 request263(catalog263 *c, uint32_t gen, uint32_t id) {
  if (!c || !gen || !id)
    return INVALID263;
  if (gen != c->generation)
    return STALE263;
  return stage(c, find263(c, id));
}
result263 program263(catalog263 *c, uint32_t gen, unsigned bank,
                     unsigned program) {
  if (!c || !gen || bank > 16383 || program > 127)
    return INVALID263;
  if (gen != c->generation)
    return STALE263;
  for (unsigned i = 0; i < c->count; i++) {
    const item263 *x = c->items + i;
    if (x->bank == bank && x->program == program)
      return stage(c, x);
  }
  return stage(c, 0);
}
result263 supply263(catalog263 *c, ticket263 t, unsigned part,
                    const digest263 *d, uint32_t handle) {
  if (!c || !same(c->pending.ticket, t))
    return STALE263;
  if (part >= c->candidate->parts)
    return INVALID263;
  if (c->pending.handles[part])
    return STALE263;
  if (!handle || !d) {
    clear(c);
    return MISSING263;
  }
  for (unsigned i = 0; i < 32; i++)
    if (c->candidate->digest[part].hash[i] != d->hash[i]) {
      clear(c);
      return CHANGED263;
    }
  c->pending.handles[part] = handle;
  return OK263;
}
result263 ready263(const catalog263 *c, ticket263 t) {
  if (!c || !same(c->pending.ticket, t))
    return STALE263;
  for (unsigned i = 0; i < c->candidate->parts; i++)
    if (!c->pending.handles[i])
      return WAIT263;
  return OK263;
}
result263 commit263(catalog263 *c, ticket263 t) {
  result263 r = ready263(c, t);
  if (r == OK263) {
    c->active = c->pending;
    clear(c);
  }
  return r;
}
result263 cancel263(catalog263 *c, ticket263 t) {
  if (!c || !same(c->pending.ticket, t))
    return STALE263;
  clear(c);
  return OK263;
}
result263 stop263(catalog263 *c, ticket263 t) {
  if (!c || !same(c->active.ticket, t))
    return STALE263;
  c->active = (binding263){0};
  return OK263;
}
uint32_t select263(void *state, uint32_t id) {
  const call263 *call = state;
  return call ? request263(call->owner, call->expected_generation, id)
              : INVALID263;
}
