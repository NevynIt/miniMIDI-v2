#define TEST
#include "demo.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void tap(unsigned n) {
  assert(send_packet(1, 144, n, 127) == L03_QUEUED);
  send_packet(1, 128, n, 0);
  assert(apply() == L03_APPLIED);
}
static unsigned level(unsigned k) {
  return (field(5 + k / 4) >> (8 * (k % 4))) & 255;
}
int main(void) {
  assert(start());
  unsigned total = 0;
  for (unsigned i = 0; i < 7; i++) {
    unsigned num = refresh();
    assert(num == (i == 6 ? 7 : 8));
    for (unsigned j = 0; j < num; j++) {
      assert(leds[j].header == 0x19 && !leds[j].b);
      total++;
    }
  }
  assert(total == 55 && !refresh());
  for (unsigned n = 0; n < 40; n++) {
    unsigned row = 4 - n / 8;
    assert(send_packet(1, 144, n, 127) == L03_QUEUED);
    send_packet(1, 144, n, 127);
    assert(!field(10) && !refresh());
    send_packet(1, 144, n, 0);
    assert(apply() == L03_APPLIED);
    assert(field(row) == ((2u << (n % 8)) - 1));
    unsigned num = refresh();
    assert(num == (n % 8 ? 1u : 2u));
    int found = 0;
    for (unsigned i = 0; i < num; i++) {
      assert(leds[i].header == 0x19);
      if (leds[i].a == n) {
        assert(leds[i].status == 0x96 && leds[i].b);
        found++;
      }
      send_packet(1, leds[i].status, leds[i].a, leds[i].b);
    }
    assert(found == 1 && !surface.waiting && !surface.count);
  }
  for (unsigned i = 0; i < 5; i++) {
    tap(82 + i);
    assert(!field(i));
  }
  for (unsigned i = 0; i < 8; i++) {
    tap(64 + i);
    assert(field(7) & (1u << i));
    for (int v = 1; v <= 3; v++) {
      send_packet(1, 176, 48 + i, v);
      assert(apply() == L03_APPLIED && level(i) == 64u + 3 * v);
      send_packet(1, 176, 48 + i, 128 - v);
      assert(apply() == L03_APPLIED && level(i) == 64);
    }
  }
  send_packet(1, 144, 98, 127);
  tap(0);
  tap(2);
  assert(field(4) == 4);
  send_packet(1, 176, 55, 127);
  send_packet(1, 128, 98, 0);
  assert(apply() == L03_APPLIED && level(7) == 63);
  for (unsigned i = 0; i < 5; i++) {
    send_packet(1, 176, 48, 3);
    apply();
  }
  assert(level(0) == 100);
  tap(91);
  tap(93);
  assert((field(7) & 768) == 768);
  send_packet(1, 144, 98, 127);
  tap(81);
  assert((field(7) & 1792) == 1024);
  send_packet(1, 128, 98, 0);
  tap(91);
  assert((field(7) & 1792) == 256);
  tap(81);
  assert(!(field(7) & 1792));
  assert(start());
  mc_packet bad = {0x18, 144, 0, 127};
  assert(mc_usb_rx(&link, session, turn(), &bad, 1) == MC_INVALID);
  send_packet(2, 144, 32, 127);
  send_packet(1, 145, 32, 127);
  send_packet(1, 176, 55, 64);
  assert(!field(9) && !field(10));
  mc_packet group[16];
  for (unsigned i = 0; i < 16; i++)
    group[i] = (mc_packet){0x1b, 176, 48, 1};
  assert(!mc_usb_rx(&link, session, turn(), group, 16) &&
         !apc_receive(&surface, &link, &music));
  assert(surface.count == 16);
  send_packet(1, 176, 48, 1);
  assert(field(11) == 1 && field(10) == 15);
  for (unsigned i = 0; i < 16; i++)
    apply();
  assert(!field(9) && !field(10) && level(0) == 100);
  // TX saturation cannot commit the cache or starve a key.
  for (int i = 0; i < 4; i++)
    assert(apc_feedback(&surface, &hub, &link, turn()) == MC_OK);
  apc_surface saved = surface;
  assert(apc_feedback(&surface, &hub, &link, turn()) == MC_BUSY);
  assert(!memcmp(&saved, &surface, sizeof surface));
  send_packet(0, 144, 93, 100);
  assert(music.count == 1 && music.event[0].data.a == 93);
  send_packet(0, 128, 93, 42);
  assert(music.event[0].data.b == 42);
  mc_window w;
  for (int i = 0; i < 4; i++)
    assert(mc_get_midi(&link, session, MC_TX, &w) == MC_OK);
  assert(refresh() == 8 && leds[0].a == 0);
  // Competing owner fills all four slots. Retry after one dispatch.
  for (int i = 0; i < 4; i++)
    assert(rival() == L03_QUEUED);
  assert(send_packet(1, 144, 35, 127) == L03_BUSY && field(10) == 1);
  assert(apply() == L03_APPLIED && field(10) == 0 && field(9));
  for (int i = 0; i < 3; i++)
    assert(apply() == L03_STALE && field(9));
  assert(apply() == L03_APPLIED && field(0) == 9);
  // Old ticket cannot commit after detach. Release all 128 notes and pedal.
  send_packet(1, 144, 36, 127);
  send_packet(0, 176, 64, 127);
  for (int i = 0; i < 128; i++)
    send_packet(0, 144, i, 90);
  assert(action_disconnect(&hub, peer));
  unsigned released = 0;
  for (unsigned i = 0; i < 9; i++) {
    apc_release(&surface, turn(), &music);
    for (unsigned j = 0; j < music.count; j++) {
      mc_event e = music.event[j];
      assert(!e.cable && !e.data.b);
      if (!released)
        assert(e.data.status == 176 && e.data.a == 64);
      else
        assert(e.data.status == 128 && e.data.a == released - 1);
      released++;
    }
  }
  apc_release(&surface, turn(), &music);
  assert(!music.count && released == 129);
  mc_session old = session;
  session.generation++;
  mc_reset(&link, session);
  assert(mc_usb_rx(&link, old, turn(), &bad, 1) == MC_DOWN);
  action_state snapshot;
  assert(action_connect(&hub, 0, &peer, &snapshot));
  apc_open(&surface, session, peer);
  assert(apply() == L03_OFFLINE && field(0) == 9 && !surface.waiting);
  assert(refresh() == 8 && leds[0].b && leds[3].b && !leds[4].b);
  printf("PASS 40 pads, all buttons, 8 knobs, pressure, cache retry, stale and "
         "129 releases. APC state %zu bytes\n",
         sizeof surface);
}
