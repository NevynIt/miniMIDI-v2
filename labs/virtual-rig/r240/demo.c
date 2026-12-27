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
static action_peer peer[2];
static action_request saved[2];
static unsigned seq[2], pending, epoch;
static action_result response;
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
unsigned start(void) {
  mm_arena arena;
  action_state s;
  if (epoch == UINT32_MAX || !mm_init(&arena, cells, AQ_DEPTH) ||
      !action_init(&hub, &arena, ++epoch, demo_specs, 2))
    return 0;
  pending = 0;
  for (unsigned i = 0; i < 2; i++) {
    seq[i] = 0;
    saved[i] = (action_request){0};
    if (!action_connect(&hub, i, peer + i, &s))
      return 0;
  }
  return 1;
}
unsigned send_action(unsigned c, unsigned id, unsigned value,
                     unsigned revision) {
  if (c >= 2 || seq[c] == UINT32_MAX)
    return L03_ERROR;
  saved[c] = (action_request){peer[c], ++seq[c], revision, id, value};
  action_status v = action_submit(&hub, saved[c]);
  pending += v == L03_QUEUED;
  return v;
}
unsigned repeat_action(unsigned c) {
  if (c >= 2 || !saved[c].sequence)
    return L03_ERROR;
  action_status v = action_submit(&hub, saved[c]);
  pending += v == L03_QUEUED;
  return v;
}
unsigned reconnect(unsigned c) {
  action_state s;
  if (c >= 2 || !action_connect(&hub, c, peer + c, &s))
    return 0;
  seq[c] = 0;
  return peer[c].ticket;
}
unsigned step(void) {
  action_status v = action_step(&hub, &response);
  if (v != L03_IDLE && v != L03_ERROR)
    pending--;
  return v;
}
unsigned read_value(unsigned c, unsigned field) {
  action_state s;
  if (c >= 2 || !action_read(&hub, peer[c], &s))
    return UINT32_MAX;
  switch (field) {
  case 0:
    return s.revision;
  case 1:
    return s.values[0];
  case 2:
    return s.values[1];
  case 3:
    return peer[c].ticket;
  case 4:
    return pending;
  case 5:
    return response.request.peer.client;
  case 6:
    return response.request.sequence;
  default:
    return UINT32_MAX;
  }
}
