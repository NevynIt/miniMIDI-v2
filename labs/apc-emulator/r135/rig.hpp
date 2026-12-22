#pragma once
#include "../r105/answer.hpp"
#include "browser.hpp"
#include "fixtures.hpp"
#include "r113/model.hpp"

namespace r135 {
// Native and WASM run identical MIDI, 48-frame blocks, reader and ACKed
// SSD1306 traffic. Only the Pico version replaces this clock and the wire.
struct LocalUSB {
  bool device() { return true; }
  bool pio() { return false; }
};
struct Rig {
  LocalUSB port;
  r96::Host<LocalUSB> host{port};
  r101::Digital io;
  r97::Speaker<r101::Digital> sink{io};
  r101::Ingress<r101::Digital> ingress{sink};
  r101::Player<r101::Digital> player{sink};
  live::Panel &panel = player.p;
  live::Music &music = panel.m;
  Sound &sound = music.library;
  r105::Answer answer;
  fixture::Reader reader;
  Browser<fixture::Reader> browser{sound, reader};
  model::Device oled;
  r113::PlayerView view;
  r113::View displayed;
  uint64_t us = 0;
  u32 last = 0;
  unsigned peak = 0, clips = 0;
  int16_t block[96]{};
  inline static Rig *owner = nullptr;
  void init() {
    owner = this;
    reader.init();
    player.init();
    host.observe = [](const r96::Event &e) { return owner->ingress.observe(e); };
    host.disconnected = [](r96::Origin o) { owner->ingress.disconnect(o); };
    host.begin(false);
    host.pc();
  }
  bool midi(unsigned cable, unsigned status, unsigned a, unsigned b = 0) {
    if (cable > 1 || status < 128 || status > 239 || a > 127 || b > 127)
      return false;
    u8 cin = u8((cable ? 16 : 32) | (status >> 4));
    bool ok =
        host.receive(host.session(r96::Origin::Pc), {cin, u8(status), u8(a), u8(b)}, u32(us));
    player.drain(host);
    return ok;
  }
  void disconnect() {
    host.detach(host.session(r96::Origin::Pc));
    player.drain(host);
    host.pc();
  }
  void poll() {
    browser.poll(u32(us));
    auto v = view.read(false, true);
    if (u32(us) - last >= 20000 || v.mode != displayed.mode || !us) {
      displayed = v;
      last = u32(us);
      browser.paint(displayed);
    }
    oled.poll(us, displayed);
    us += 100;
  }
  void render() {
    player.drain(host);
    player.score();
    answer.before(music);
    music.render(block, 48);
    answer.meters(music);
    int16_t mono[48];
    auto fold = r97::fold48(block, mono, 32767);
    view.publish(player, answer, fold.peak,
                 player.bank ? r113::Bank::Flash : r113::Bank::Synth);
    for (auto x : block) {
      peak = std::max(peak, unsigned(std::abs(int(x))));
      clips += std::abs(int(x)) >= 32767;
    }
    for (unsigned i = 0; i < 10; ++i)
      poll();
  }
  u32 lamp(unsigned i) {
    if (i >= 55)
      return 0;
    auto p = live::panelPacket(i, panel.lamp(int(i)));
    return (u32(p[1]) << 16) | (p[2] << 8) | p[3];
  }
  void fault(unsigned which, unsigned value) {
    switch (which) {
    case 0:
      reader.delay = value;
      break;
    case 1:
      reader.failNext = value;
      break;
    case 2:
      reader.stuck = value;
      break;
    case 3:
      reader.corruptNext = value;
      break;
    case 4:
      reader.injectStale = value;
      break;
    case 5:
      oled.bus.fault = value == 1   ? model::Wire::Absent
                       : value == 2 ? model::Wire::Stuck
                                    : model::Wire::None;
      break;
    case 6:
      reader.absent = value;
      break;
    case 7:
      disconnect();
      break;
    }
  }
  unsigned source() const {
    auto *it = browser.current();
    return it ? it->id.source : 0;
  }
  unsigned layers() const {
    unsigned used = 0;
    for (unsigned b = sound.mask; b; b &= b - 1)
      used |= 1u << sound.voices[__builtin_ctz(b)].slot;
    return used;
  }
};
} // namespace r135
