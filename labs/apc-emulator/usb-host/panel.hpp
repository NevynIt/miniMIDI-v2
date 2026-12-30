#pragma once
#include "../performance/panel.hpp"
#include "instrument.hpp"

// The host uses the same C++ as the two browser workbenches. Shift + Stop
// switches surfaces. Clear live keys on both sides, keeping their own music.
struct UsbPanel {
  Instrument standard;
  live::Panel classic;
  bool legacy = false, shift = false;
  unsigned char leds[128]{}, destinations[128]{}, velocity[128]{};
  void init() {
    standard.init();
    classic.init();
  }
  void release() {
    standard.panic();
    classic.stop();
    classic.lost();
    shift = false;
  }
  void event(int cable, int status, int note, int value) {
    if (cable > 1 || note > 127 || value > 127)
      return;
    if (cable == 1 && ((status & 240) == 144 || (status & 240) == 128)) {
      bool on = (status & 240) == 144 && value;
      if (note == 98)
        shift = on;
      if (note == 81 && shift && on) {
        release();
        legacy = !legacy;
        standard.nav(0);
        return;
      }
    }
    if (legacy)
      classic.event(cable, status, note, value);
    else
      standard.event((cable << 16) | (status << 8) | note, value);
  }
  // 64 frames at 48 kHz. The mk2 has no audio endpoint. A MIDI register
  // can drive a second USB-MIDI device through a hub.
  void render(short *pcm) {
    if (legacy)
      classic.m.render(pcm, 64);
    else
      for (int i = 0; i < 64; i += 32)
        standard.render(pcm + i, leds, destinations, velocity);
  }
  auto packet(int index) const {
    int v = leds[live::noteAt(index)];
    int code = (index < 40 && (v & 128) ? 0x9600 : 0x9000) | (v & 127);
    return live::panelPacket(index, legacy ? classic.lamp(index) : code);
  }
};
