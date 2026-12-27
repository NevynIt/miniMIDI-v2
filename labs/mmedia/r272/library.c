#include "library.h"
_Static_assert(ACTION_VERSION == 1 && FW_FRAMES == 32 && CAP263 <= 255,
               "incompatible ABI");
static bool reduce(uint32_t old, uint32_t value, uint32_t *actual) {
  (void)old;
  *actual = value;
  return value != 0;
}
static status272 status(result263 r) {
  switch (r) {
  case OK263:
    return OK272;
  case MISSING263:
    return MISSING272;
  case WAIT263:
    return WAIT272;
  case STALE263:
    return STALE272;
  case CHANGED263:
    return CHANGED272;
  case INVALID263:
    return INVALID272;
  default:
    return REFUSED272;
  }
}
bool init272(library272 *u, mm_arena *a, const item263 *items, unsigned n,
             uint32_t gen) {
  if (!u || !a)
    return false;
  *u = (library272){0};
  const action_spec spec = {APPLIED272, 0, reduce};
  return mount263(&u->catalog, items, n, gen) == OK263 &&
         action_init(&u->hub, a, gen, &spec, 1) &&
         action_connect(&u->hub, 0, &u->peer, &u->applied) &&
         search272(u, 0, 0) == OK272;
}
static unsigned fold(unsigned char x) {
  return x >= 'A' && x <= 'Z' ? x + 32 : x;
}
status272 search272(library272 *u, const char *q, unsigned len) {
  if (len > QUERY272 || (!q && len))
    return INVALID272;
  for (unsigned i = 0; i < len; i++)
    if (q[i] < 32 || q[i] > 126)
      return INVALID272;
  u->page = u->count = 0;
  for (unsigned i = 0; i < u->catalog.count; i++) {
    const char *s = u->catalog.items[i].name;
    for (unsigned pos = 0; pos + len <= 31 && s[pos]; pos++) {
      unsigned j = 0;
      while (j < len && fold(s[pos + j]) == fold(q[j]))
        j++;
      if (j == len) {
        u->rows[u->count++] = i;
        break;
      }
    }
  }
  return OK272;
}
status272 page272(library272 *u, unsigned page) {
  if (page > (CAP263 - 1) / PAGE272 || page * PAGE272 >= u->count)
    return INVALID272;
  u->page = page;
  return OK272;
}
const item263 *row272(const library272 *u, unsigned row) {
  unsigned i = u->page * PAGE272 + row;
  return row < PAGE272 && i < u->count ? u->catalog.items + u->rows[i] : 0;
}
status272 choose272(library272 *u, uint32_t id) {
  return status(request263(&u->catalog, u->catalog.generation, id));
}
status272 supply272(library272 *u, ticket263 t, unsigned part,
                    const digest263 *d, uint32_t handle) {
  return status(supply263(&u->catalog, t, part, d, handle));
}
status272 cancel272(library272 *u, ticket263 t) {
  return status(cancel263(&u->catalog, t));
}
status272 audition272(const library272 *u, ticket263 t, binding263 *out) {
  if (!out)
    return INVALID272;
  const catalog263 *c = &u->catalog;
  const ticket263 active = c->active.ticket;
  if (t.id && t.id == active.id && t.serial == active.serial &&
      t.generation == active.generation)
    *out = c->active;
  else {
    result263 r = ready263(c, t);
    if (r != OK263)
      return status(r);
    *out = c->pending;
  }
  return out->format == MODULE263 ? UNSUPPORTED272 : OK272;
}
status272 apply272(library272 *u, ticket263 t, uint32_t revision) {
  result263 r = ready263(&u->catalog, t);
  if (r != OK263)
    return status(r);
  if (u->sequence == UINT32_MAX)
    return REFUSED272;
  action_request request = {u->peer, ++u->sequence, revision, APPLIED272, t.id};
  if (action_submit(&u->hub, request) != L03_QUEUED)
    return REFUSED272;
  action_result result;
  action_status s = action_step(&u->hub, &result);
  if (s == L03_STALE)
    return STALE272;
  if (s != L03_APPLIED && s != L03_UNCHANGED)
    return REFUSED272;
  // Dedicated hub, no other producer or callbacks between ready and commit.
  if (result.state.values[0] != t.id || commit263(&u->catalog, t) != OK263)
    return REFUSED272;
  u->applied = result.state;
  return OK272;
}
