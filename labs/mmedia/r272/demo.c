#include "bank.h"
#include "library.h"
#include "samples.inc"
static const item263 items[] = {
#include "items.inc"
};
static library272 u;
static _Alignas(64) mm_cell cells[AQ_DEPTH];
static prepared247 zones[3];
static char query[QUERY272 + 1];
static int16_t pcm[32 * 750];
static unsigned parts, preview;
char *query272(void) { return query; }
int16_t *audio272(void) { return pcm; }
static status272 boot(void) {
  mm_arena a;
  parts = preview = 0;
  if (!mm_init(&a, cells, AQ_DEPTH) || !init272(&u, &a, items, 5, 1))
    return REFUSED272;
  const unsigned char *src[] = {sample0, sample1, sample2};
  for (unsigned i = 0; i < 3; i++) {
    zone247 z = {.pcm = {src[i], i == 2 ? 192 : 3200, i == 2 ? 32 : 1600,
                         i == 2 ? 3 : 2, i == 2 ? 2 : 1, LEFT230},
                 .hz = i == 2 ? 48000 : 22050,
                 .root = 60,
                 .low = 50,
                 .high = 72,
                 .soft = 1,
                 .hard = 127,
                 .bank = items[i].bank,
                 .program = items[i].program};
    if (!prepare247(zones + i, &z))
      return REFUSED272;
  }
  return OK272;
}
// Demo-only offline renderer, separate from the target controller.
static status272 play(ticket263 t, unsigned key) {
  binding263 b;
  status272 s = audition272(&u, t, &b);
  if (s != OK272)
    return s;
  if (key < 50 || key > 72 || t.id < 101 || t.id > 103 ||
      b.handles[0] != t.id * 10 + 1)
    return INVALID272;
  unsigned i = t.id - 101;
  player247 p = {.zones = zones + i,
                 .count = 1,
                 .ready = 1,
                 .program = items[i].program,
                 .bank = items[i].bank};
  for (unsigned j = 0; j < 750; j++) {
    fw_midi m = {144, key, 110};
    fw_block block = {{j * 32, 48000, 32}, &m, j == 0};
    p.out = pcm + j * 32;
    if (pb247(&p, &block) != 32 || p.misses)
      return REFUSED272;
  }
  preview = t.id;
  return OK272;
}
unsigned act272(unsigned op, unsigned v) {
  catalog263 *c = &u.catalog;
  ticket263 t = c->pending.ticket;
  switch (op) {
  case 0:
    return boot();
  case 1:
    return search272(&u, query, v);
  case 2:
    return page272(&u, v);
  case 3:
    parts = 0;
    return choose272(&u, v);
  case 4:
  case 5: {
    if (!c->candidate || parts >= c->candidate->parts)
      return INVALID272;
    status272 s = supply272(&u, t, parts, &c->candidate->digest[parts],
                            op == 5 ? 0 : t.id * 10 + parts + 1);
    if (s == OK272)
      parts++;
    return s;
  }
  case 6:
    return cancel272(&u, t);
  case 7:
    return apply272(&u, t, v);
  case 8:
    return play(t, v);
  case 9:
    return play(c->active.ticket, v);
  default:
    return INVALID272;
  }
}
unsigned state272(unsigned i) {
  const catalog263 *c = &u.catalog;
  switch (i) {
  case 0:
    return u.count;
  case 1:
    return u.page;
  case 2:
    return c->pending.ticket.id;
  case 3:
    return c->candidate ? parts : 0;
  case 4:
    return c->candidate ? c->candidate->parts : 0;
  case 5:
    return u.applied.values[0];
  case 6:
    return u.applied.revision;
  case 7:
    return c->active.ticket.id;
  case 8:
    return preview;
  default: {
    const item263 *x = row272(&u, i - 9);
    return x ? x->id : 0;
  }
  }
}
