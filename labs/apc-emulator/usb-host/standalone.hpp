#pragma once
#include "panel.hpp"
#include "speaker-profile.hpp"
namespace standalone {
// USB owns one packet per millisecond. The music core renders 64 frames at
// a time. Never discard the extra 16 frames at the packet boundary.
struct Packet : AudioPacket {
  Byte lamps[55][4];
  Byte destinations[128], velocity[128];
};
struct Music {
  UsbPanel panel;
  unsigned cursor = 64;
  int16_t block[128];
  uint32_t generation = 0;
  void sync(uint32_t current) {
    if (generation == current)
      return;
    generation = current;
    panel.release();
    cursor = 64;
  }
  void event(const Event &e) {
    if (e.generation == generation)
      panel.event(e.midi[0] >> 4, e.midi[1], e.midi[2], e.midi[3]);
  }
  void render(Packet &out) {
    out.generation = generation;
    for (int i = 0; i < 48; ++i) {
      if (cursor == 64) {
        panel.render(block);
        if (!panel.legacy) {
          for (int j = 63; j >= 0; --j)
            block[2 * j] = block[2 * j + 1] = block[j];
        }
        cursor = 0;
      }
      out.pcm[i * 2] = block[cursor * 2];
      out.pcm[i * 2 + 1] = block[cursor * 2 + 1];
      ++cursor;
    }
    for (int i = 0; i < 55; ++i)
      memcpy(out.lamps[i], panel.packet(i).data(), 4);
    if (panel.legacy) {
      memset(out.destinations, 0, 128);
      memset(out.velocity, 0, 128);
    } else {
      memcpy(out.destinations, panel.destinations, 128);
      memcpy(out.velocity, panel.velocity, 128);
    }
  }
};
} // namespace standalone
