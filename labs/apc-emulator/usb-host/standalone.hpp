#pragma once
#include "panel.hpp"
#include <cstdint>
#include <cstring>

// R184's full-speed speaker profile. Select by descriptor, including the
// alternate setting and endpoint. Leave async feedback and capture alone.
namespace standalone {
using Byte = uint8_t;
struct Speaker {
  Byte interface = 0, alternate = 0, endpoint = 0, attributes = 0;
  uint16_t maxPacket = 0;
  bool setRate = false;
  explicit operator bool() const { return endpoint != 0; }

  static Speaker find(const Byte *p, unsigned size) {
    if (size < 9 || p[0] != 9 || p[1] != 2 || size != (p[2] | p[3] << 8))
      return {};
    Speaker s;
    bool stream = false, pcm = false, format = false, fixed = false;
    auto ready = [&] {
      return stream && pcm && format && s && (fixed || s.setRate);
    };
    for (unsigned i = 9; i < size;) {
      const auto *d = p + i;
      unsigned len = d[0];
      if (len < 2 || len > size - i)
        return {};
      i += len;
      if (d[1] == 4) {
        if (ready())
          return s;
        if (len < 9)
          return {};
        stream = d[3] && d[4] == 1 && d[5] == 1 && d[6] == 2 && d[7] == 0;
        s = {d[2], d[3]};
        pcm = format = fixed = false;
      } else if (stream && d[1] == 0x24 && len >= 7 && d[2] == 1) {
        pcm = d[5] == 1 && d[6] == 0;
      } else if (stream && d[1] == 0x24 && len >= 11 && d[2] == 2) {
        if (d[3] != 1 || d[4] != 2 || d[5] != 2 || d[6] != 16 || !d[7] ||
            len < 8u + 3u * d[7])
          continue;
        fixed = d[7] == 1;
        for (unsigned n = 0; n < d[7]; ++n) {
          auto rate = d + 8 + n * 3;
          if ((rate[0] | rate[1] << 8 | rate[2] << 16) == 48000)
            format = true;
        }
      } else if (stream && d[1] == 5 && len >= 7) {
        unsigned capacity = d[4] | d[5] << 8;
        if (d[2] > 0 && d[2] <= 15 && (d[3] == 9 || d[3] == 13) &&
            capacity >= 192 && capacity <= 1023 && d[6] == 1 &&
            (len < 9 || d[8] == 0)) {
          s.endpoint = d[2];
          s.attributes = d[3];
          s.maxPacket = capacity;
        }
      } else if (stream && s && d[1] == 0x25 && len >= 4 && d[2] == 1) {
        s.setRate = d[3] & 1;
      }
    }
    return ready() ? s : Speaker{};
  }
};

// USB owns one packet per millisecond. The music core renders 64 frames at
// a time. Never discard the extra 16 frames at the packet boundary.
struct Event {
  uint32_t generation;
  Byte midi[4];
};
struct Packet {
  uint32_t generation;
  int16_t pcm[48 * 2];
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
