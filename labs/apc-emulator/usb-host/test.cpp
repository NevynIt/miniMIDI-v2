#include "panel.hpp"
#include <cassert>
#include <cstdio>
static UsbPanel p;
static short buffer[128];
static void tap(int note) {
  p.event(1, 144, note, 100);
  p.event(1, 128, note, 0);
}
static void change() {
  p.event(1, 144, 98, 100);
  tap(81);
  p.event(1, 128, 98, 0);
}
static void checkLamps() {
  p.render(buffer);
  for (int i = 0; i < 55; ++i) {
    auto packet = p.packet(i);
    assert(packet[0] == 0x19 && packet[1] >= 0x90 && packet[1] < 0xa0);
    assert(packet[2] == live::noteAt(i) && packet[3] < 128);
  }
}
int main() {
  p.init();
  checkLamps();
  p.event(0, 144, 60, 101);
  checkLamps();
  assert(p.standard.count == 1 && p.standard.sound.active);
  tap(live::noteAt(22)); // first external MIDI register
  checkLamps();
  assert(p.destinations[60] == 1 && p.velocity[60] == 101);
  tap(85);
  for (int i = 0; i < 8; i++) {
    tap(live::noteAt(32 + i));
    checkLamps();
    assert(p.standard.alternate && p.standard.mode == i);
  }
  change();
  assert(p.legacy && !p.standard.count);
  for (int i = live::MIDI; i <= live::Name; ++i) {
    p.classic.setPage(i);
    assert(p.classic.page == i);
    checkLamps();
  }
  tap(91);
  checkLamps();
  change();
  checkLamps();
  assert(!p.legacy && !p.destinations[60] &&
         !p.classic.m.seq.transport().playing);
  tap(66); // detail
  tap(66); // overview
  assert(p.standard.overview);
  p.standard.song.bpm = 300;
  tap(91);
  auto advanceTo = [](int goal) {
    for (int i = 0; i < 1300; ++i) {
      checkLamps();
      if (p.leds[50] == goal)
        return;
    }
    assert(false);
  };
  advanceTo(3);
  assert(p.leds[73] == 0 && p.leds[live::noteAt(24)] == 131);
  const int cell = live::noteAt(25); // slot 2, step 4
  p.event(1, 144, cell, 80);
  advanceTo(4);
  assert(p.leds[73] == 1 && p.leds[live::noteAt(0)] == 131);
  p.event(0, 144, 73, 53);
  p.event(1, 128, cell, 0);
  p.event(0, 128, 73, 0);
  const auto &hit = p.standard.song.track[1][0][3].hits[0];
  assert(hit.note == 74 && hit.velocity == 53);
  assert(!p.standard.song.track[1][0][7].hits[0].note);
  advanceTo(8);
  assert(p.leds[73] == 2 && p.leds[live::noteAt(0)] == 131);
  advanceTo(31);
  advanceTo(0);
  assert(p.leds[73] == 0);
  tap(91);
  tap(69);
  tap(live::noteAt(24));
  tap(live::noteAt(39));
  assert(p.standard.notice == 5);
  p.standard.song.preset(0);
  tap(live::noteAt(16));
  tap(live::noteAt(39));
  assert(hit.note == 74 && hit.velocity == 53);
  tap(91);
  p.release();
  checkLamps();
  assert(!p.standard.playing);
  printf("USB host events, A/B, classic pages, LEDs, external MIDI, unplug OK. "
         "State %zu bytes on host.\n",
         sizeof p);
}
