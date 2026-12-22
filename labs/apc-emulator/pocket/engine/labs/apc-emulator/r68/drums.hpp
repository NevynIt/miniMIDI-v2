#pragma once
#include <stdint.h>

// Short one-shot previews for the eight pad groups. Adapt the triangle and
// xorshift noise from Sequencer's pico/kit.hpp. Snapshot tuning and decay per
// strike so a kit change cannot retune a ringing voice.
namespace apc::map {
struct Drums {
  struct Voice {
    uint32_t phase = 0, step = 0;
    int level = 0, decay = 0;
  };
  Voice voices[8]{};
  uint32_t noise = 1;
  bool hit(unsigned kit, unsigned voice, unsigned velocity) {
    if (kit >= 8 || voice >= 8 || velocity < 1 || velocity > 127)
      return false;
    constexpr unsigned pitch[] = {74, 198, 3080, 730, 139, 371, 1040, 1860};
    constexpr unsigned tune[] = {128, 93, 158, 112, 188, 78, 144, 211};
    constexpr int decay[] = {11, 10, 9, 10, 11, 12, 9, 12};
    voices[voice] = {0, pitch[voice] * tune[kit] * 699u, int(velocity) * 128,
                     decay[voice] + int(kit % 3) - 1};
    return true;
  }
  int sample() {
    int sum = 0;
    for (unsigned i = 0; i < 8; i++) {
      auto &v = voices[i];
      if (!v.level)
        continue;
      v.level -= 1 + (v.level >> v.decay);
      v.phase += v.step + ((i == 0 || i == 4) ? unsigned(v.level) * 800u : 0);
      int ramp = int(v.phase >> 23) - 256;
      int wave = (ramp < 0 ? -ramp : ramp) - 128;
      noise ^= noise << 13;
      noise ^= noise >> 17;
      noise ^= noise << 5;
      const int air = int(noise >> 24) - 128;
      if (i == 1 || i == 2 || i == 7)
        wave = (wave + air * (i == 1 ? 3 : 6)) / 6;
      if (i == 3 || i == 6)
        wave = (wave + air) / 2;
      if (i == 5)
        wave = (wave + (int((v.phase * 3) >> 24) - 128)) / 2;
      sum += wave * v.level / 256;
    }
    return sum;
  }
};
} // namespace apc::map
