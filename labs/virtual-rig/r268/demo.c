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
#include "room.h"
#include "surface.h"
static room r;
static mc_link link;
static uint32_t epoch, local_seq;
static surface_view local;
static room_trace trace;
unsigned start(void) {
  mm_arena arena;
  r = (room){0};
  local_seq = 0;
  if (epoch == UINT32_MAX || !mm_init(&arena, cells, AQ_DEPTH) ||
      !action_init(&hub, &arena, ++epoch, demo_specs, 2))
    return 0;
  return surface_attach(&local, &hub, 0, NULL) && room_connect(&r, &hub, &link);
}
unsigned command(unsigned op, unsigned value) {
  trace = (room_trace){0};
  switch (op) {
  case 0:
    trace = room_step(&r, &hub, &link);
    if (!surface_refresh(&local, &hub, NULL))
      return L03_ERROR;
    return trace.received;
  case 1:
    return room_send(&r, 1, value, 0, NORMAL);
  case 2:
    return room_send(&r, 1, value, 2, NORMAL);
  case 3:
    return room_send(&r, 1, value, 0, LOSS);
  case 4:
    return room_send(&r, 1, value, 0, TWICE);
  case 5:
    return room_leave(&r, &hub, &link) ? L03_IDLE : L03_OFFLINE;
  case 6:
    return room_connect(&r, &hub, &link) ? L03_IDLE : L03_ERROR;
  case 7:
    return action_submit(&hub,
                         (action_request){local.peer, ++local_seq,
                                          local.applied.revision, 1, value});
  case 8:
    return room_send(&r, 1, value, 256, NORMAL);
  default:
    return L03_ERROR;
  }
}
unsigned field(unsigned i) {
  unsigned a[] = {r.count,
                  r.online,
                  r.remote.peer.ticket,
                  trace.seq,
                  trace.dropped,
                  trace.retired,
                  trace.result.request.peer.client,
                  trace.result.request.sequence,
                  local.applied.revision,
                  local.applied.values[0],
                  r.remote.applied.revision,
                  r.remote.applied.values[0],
                  sizeof(room)};
  return i < sizeof(a) / sizeof(*a) ? a[i] : 0;
}
#ifndef __wasm__
#include <stdio.h>
int main(void) {
  unsigned op, value;
  if (!start())
    return 1;
  while (scanf("%u%u", &op, &value) == 2) {
    printf("%u,%u,%u", op, value, command(op, value));
    for (unsigned i = 0; i < 13; i++)
      printf(",%u", field(i));
    puts("");
  }
}
#endif
