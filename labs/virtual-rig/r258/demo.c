#include "action.h"
#include <stddef.h>
#ifdef __wasm__
void *memset(void *d, int v, size_t n) {
  while (n)
    ((unsigned char *)d)[--n] = v;
  return d;
}
void *memcpy(void *d, const void *s, size_t n) {
  while (n) {
    --n;
    ((unsigned char *)d)[n] = ((const unsigned char *)s)[n];
  }
  return d;
}
#endif
static _Alignas(64) mm_cell cells[AQ_DEPTH];
static action_hub hub;
static bool level(uint32_t old, uint32_t v, uint32_t *out) {
  (void)old;
  *out = v > 100 ? 100 : v;
  return true;
}
static bool mute(uint32_t old, uint32_t v, uint32_t *out) {
  (void)old;
  *out = v;
  return v <= 1;
}
const action_spec demo_specs[] = {{1, 64, level}, {2, 0, mute}};
#include "surface.h"
static surface_view view[2];
static mc_link link;
static uint32_t seq[2], epoch;
static action_result result;
static mc_frame saved;
unsigned start(void) {
  mm_arena arena;
  if (epoch == UINT32_MAX || !mm_init(&arena, cells, AQ_DEPTH) ||
      !action_init(&hub, &arena, ++epoch, demo_specs, 2))
    return 0;
  seq[0] = seq[1] = 0;
  view[0].page = 0;
  view[1].page = 1;
  result = (action_result){0};
  saved = (mc_frame){0};
  return surface_attach(view, &hub, 0, NULL) &&
         surface_attach(view + 1, &hub, 1, &link);
}
static unsigned wire(mc_frame f) {
  if (!link.session.id)
    return L03_OFFLINE;
  return mc_put_bytes(&link, link.session, MC_RX, &f) == MC_OK ? L03_QUEUED
                                                               : L03_BUSY;
}
unsigned command(unsigned op, unsigned value) {
  switch (op) {
  case 0:
  case 1: {
    if (seq[op] == UINT32_MAX)
      return L03_EXHAUSTED;
    surface_view *v = view + op;
    action_request r = {v->peer, ++seq[op], v->applied.revision, v->page + 1,
                        value};
    if (!op)
      return action_submit(&hub, r);
    saved = surface_encode(r);
    return wire(saved);
  }
  case 2:
    return surface_poll(&hub, view + 1, &link);
  case 3: {
    action_status s = action_step(&hub, &result);
    if (!surface_refresh(view, &hub, NULL) ||
        (link.session.id && !surface_refresh(view + 1, &hub, &link)))
      return L03_ERROR;
    return s;
  }
  case 4:
    if (!surface_attach(view + 1, &hub, 1, &link))
      return L03_ERROR;
    seq[1] = 0;
    return L03_IDLE;
  case 5:
  case 6:
    view[op - 5].page ^= 1;
    return L03_IDLE;
  case 7:
    return wire(saved);
  case 9:
    return surface_detach(view + 1, &hub, &link) ? L03_IDLE : L03_OFFLINE;
  case 8:
    return wire((mc_frame){.size = 1});
  default:
    return L03_ERROR;
  }
}
unsigned field(unsigned i) {
  if (i < 10) {
    surface_view *v = view + i / 5;
    switch (i % 5) {
    case 0:
      return v->page;
    case 1:
      return v->peer.ticket;
    case 2:
      return v->applied.revision;
    default:
      return v->applied.values[i % 5 - 3];
    }
  }
  if (i == 10)
    return result.request.peer.client;
  if (i == 11)
    return result.request.sequence;
  if (i == 12)
    return link.bytes[MC_RX].cursor.write - link.bytes[MC_RX].cursor.read;
  if (i == 14)
    return !!link.session.id;
  return sizeof(surface_view);
}
#ifndef __wasm__
#include <stdio.h>
int main(void) {
  unsigned op, value;
  if (!start())
    return 1;
  while (scanf("%u%u", &op, &value) == 2) {
    printf("%u,%u,%u", op, value, command(op, value));
    for (unsigned i = 0; i < 15; i++)
      printf(",%u", field(i));
    puts("");
  }
}
#endif
