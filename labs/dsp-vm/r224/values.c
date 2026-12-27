#include "values.h"
_Static_assert(MM_MEMORY_VERSION == 1 && FW_FRAMES == LIMIT224, "R207");
static bool valid(const spec224 *s) {
  if (!s->name || !*s->name || s->low > s->initial || s->initial > s->high)
    return false;
  switch (s->type) {
  case BOOL224:
    return s->unit == GATE224 && s->low >= 0 && s->high <= 1;
  case CC224:
    return s->unit == MIDI224 && s->low >= 0 && s->high <= 127;
  case INT224:
    return s->unit == SEMITONE224 || (s->unit == MS224 && s->low >= 0);
  case FIXED224:
    return (s->unit == PAN224 || s->unit == BASIS224) && s->high <= 10000 &&
           s->low >= (s->unit == PAN224 ? -10000 : 0);
  default:
    return false;
  }
}
result224 init224(bank224 *b, mm_arena *a, const spec224 *s, uint32_t n,
                  uint32_t id) {
  if (!b || !a || !s || !n || n > LIMIT224 || !id)
    return INVALID224;
  for (unsigned i = 0; i < n; i++)
    if (!valid(s + i))
      return INVALID224;
  mm_cell *c = mm_reserve(a, 1);
  if (!c)
    return EXHAUSTED224;
  for (unsigned i = 0; i < n; i++)
    c->pcm[i] = s[i].initial;
  b->cell = c;
  b->spec = s;
  b->count = n;
  b->schema = id;
  b->revision = 1;
  b->remote_revision = 0;
  b->stamp.frame = 0;
  b->stamp.order = 0;
  b->stamp.writer = 0;
  return OK224;
}
result224 get224(const bank224 *b, unsigned i, write224 *w) {
  if (!b || !b->cell || !w || i >= b->count)
    return INVALID224;
  w->slot = i;
  w->type = b->spec[i].type;
  w->unit = b->spec[i].unit;
  w->value = b->cell->pcm[i];
  return OK224;
}
static result224 check(const bank224 *b, stamp224 t) {
  if (!b || !b->cell || !t.writer)
    return INVALID224;
  if (b->revision == UINT32_MAX)
    return EXHAUSTED224;
  if (b->stamp.writer &&
      (t.frame < b->stamp.frame ||
       (t.frame == b->stamp.frame && t.order <= b->stamp.order)))
    return ORDER224;
  return OK224;
}
static void commit(bank224 *b, stamp224 t) {
  b->stamp.frame = t.frame;
  b->stamp.order = t.order;
  b->stamp.writer = t.writer;
  b->revision++;
}
result224 set224(bank224 *b, stamp224 t, const write224 *w, unsigned n) {
  result224 rc = check(b, t);
  if (rc)
    return rc;
  if (!w || !n || n > LIMIT224)
    return INVALID224;
  for (unsigned i = 0; i < n; i++) {
    if (w[i].slot >= b->count)
      return INVALID224;
    const spec224 *s = b->spec + w[i].slot;
    if (w[i].type != s->type || w[i].unit != s->unit)
      return TYPE224;
    if (w[i].value < s->low || w[i].value > s->high)
      return RANGE224;
  }
  for (unsigned i = 0; i < n; i++)
    b->cell->pcm[w[i].slot] = w[i].value;
  commit(b, t);
  return OK224;
}
result224 snapshot_get224(const bank224 *b, snapshot224 *s) {
  if (!b || !b->cell || !s)
    return INVALID224;
  s->stamp.frame = b->stamp.frame;
  s->stamp.order = b->stamp.order;
  s->stamp.writer = b->stamp.writer;
  s->schema = b->schema;
  s->revision = b->revision;
  s->count = b->count;
  for (unsigned i = 0; i < LIMIT224; i++)
    s->values[i] = i < b->count ? b->cell->pcm[i] : 0;
  return OK224;
}
result224 receive224(bank224 *b, stamp224 t, const snapshot224 *s) {
  result224 rc = check(b, t);
  if (rc)
    return rc;
  if (!s || s->schema != b->schema || s->count != b->count)
    return INVALID224;
  if (s->revision <= b->remote_revision)
    return STALE224;
  for (unsigned i = 0; i < b->count; i++)
    if (s->values[i] < b->spec[i].low || s->values[i] > b->spec[i].high)
      return RANGE224;
  for (unsigned i = 0; i < b->count; i++)
    b->cell->pcm[i] = s->values[i];
  b->remote_revision = s->revision;
  commit(b, t);
  return OK224;
}
#if UINTPTR_MAX == UINT32_MAX
_Static_assert(sizeof(bank224) == 40 && sizeof(snapshot224) == 96 &&
                   sizeof(spec224) == 12 && sizeof(write224) == 6,
               "layout");
#endif
