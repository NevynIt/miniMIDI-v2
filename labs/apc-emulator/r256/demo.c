#include "apc.h"
#ifdef __wasm__
#include <stddef.h>
void *memset(void *d, int c, size_t n) {
  uint8_t *p = d;
  while (n--)
    *p++ = c;
  return d;
}
void *memcpy(void *d, const void *s, size_t n) {
  uint8_t *p = d;
  const uint8_t *q = s;
  while (n--)
    *p++ = *q++;
  return d;
}
#endif
// R240 hub, actual R209 queues. Pure demo reducers, no instrument.
static _Alignas(64) mm_cell cells[AQ_DEPTH];
static action_hub hub;
static action_peer peer, other;
static mc_link link;
static apc_surface surface;
static mc_session session;
static mc_window music;
static mc_packet leds[8];
static uint32_t count, epoch, other_seq, pending;
static uint64_t frame;
static bool locked;
static bool row(uint32_t old, uint32_t v, uint32_t *out) {
  (void)old;
  *out = v;
  return !locked && v <= 255;
}
static bool levels(uint32_t old, uint32_t v, uint32_t *out) {
  (void)old;
  *out = 0;
  for (unsigned i = 0; i < 32; i += 8) {
    unsigned x = (v >> i) & 255;
    *out |= (x > 100 ? 100 : x) << i;
  }
  return true;
}
static bool transport(uint32_t old, uint32_t v, uint32_t *out) {
  (void)old;
  *out = v;
  return v < 2048;
}
static fw_clock turn(void) {
  fw_clock c = {frame, 48000, 32};
  frame += 32;
  return c;
}
unsigned start(void) {
  mm_arena arena;
  action_spec specs[8];
  action_state s;
  for (unsigned i = 0; i < 8; i++) {
    bool level = i == 5 || i == 6;
    specs[i] = (action_spec){APC_BASE + i, level ? 0x40404040u : 0,
                             level    ? levels
                             : i == 7 ? transport
                                      : row};
  }
  if (!mm_init(&arena, cells, AQ_DEPTH) ||
      !action_init(&hub, &arena, ++epoch, specs, 8) ||
      !action_connect(&hub, 0, &peer, &s) ||
      !action_connect(&hub, 1, &other, &s))
    return 0;
  session = (mc_session){42, epoch};
  mc_reset(&link, session);
  apc_open(&surface, session, peer);
  frame = pending = other_seq = count = music.count = 0;
  locked = false;
  return 1;
}
unsigned send_packet(unsigned cable, unsigned status, unsigned a, unsigned b) {
  mc_packet packet = {(cable << 4) | (status >> 4), status, a, b};
  if (mc_usb_rx(&link, session, turn(), &packet, 1) != MC_OK ||
      apc_receive(&surface, &link, &music) != MC_OK)
    return L03_ERROR;
  return apc_dispatch(&surface, &hub);
}
unsigned apply(void) {
  action_result result;
  action_status r = action_step(&hub, &result);
  if (r != L03_IDLE && r != L03_ERROR)
    if (!apc_reply(&surface, &result) &&
        result.request.peer.client == other.client)
      pending--;
  apc_dispatch(&surface, &hub);
  return r;
}
unsigned rival(void) {
  action_state s;
  if (!action_read(&hub, other, &s))
    return L03_ERROR;
  action_status r =
      action_submit(&hub, (action_request){other, ++other_seq, s.revision,
                                           APC_BASE, s.values[0] ^ 1u});
  if (r == L03_QUEUED)
    pending++;
  return r;
}
void refuse(unsigned v) { locked = v != 0; }
unsigned refresh(void) {
  fw_clock c;
  count = 0;
  mc_result r = apc_feedback(&surface, &hub, &link, turn());
  if (r == MC_EMPTY)
    return 0;
  if (r != MC_OK || mc_usb_tx(&link, session, leds, 8, &c, &count) != MC_OK)
    return 99;
  return count;
}
unsigned lamp(unsigned i) {
  if (i >= count)
    return 0;
  mc_packet p = leds[i];
  return ((uint32_t)p.header << 24) | (p.status << 16) | (p.a << 8) | p.b;
}
unsigned field(unsigned i) {
  action_state s;
  if (!action_read(&hub, peer, &s))
    return 0;
  if (i < 8)
    return s.values[i];
  if (i == 8)
    return s.revision;
  if (i == 9)
    return surface.waiting;
  if (i == 10)
    return surface.count;
  if (i == 11)
    return surface.dropped;
  if (i == 13)
    return pending;
  if (i == 12 && music.count) {
    fw_midi m = music.event[0].data;
    return (m.status << 16) | (m.a << 8) | m.b;
  }
  return 0;
}
#ifndef __wasm__
#ifndef TEST
#include <assert.h>
#include <stdio.h>
int main(void) {
  assert(start());
  unsigned op, c, s, n, v;
  while (scanf("%u%u%u%u%u", &op, &c, &s, &n, &v) == 5) {
    unsigned r = 0;
    switch (op) {
    case 0:
      r = send_packet(c, s, n, v);
      break;
    case 1:
      r = apply();
      break;
    case 2:
      r = rival();
      break;
    case 3:
      refuse(v);
      break;
    case 4:
      r = refresh();
      break;
    }
    printf("%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n", op, r, field(8), field(0),
           field(5) & 255, field(7), field(9), field(10), op ? 0 : field(12),
           op == 4 ? lamp(0) : 0, op == 4 ? lamp(1) : 0);
  }
}
#endif
#endif
