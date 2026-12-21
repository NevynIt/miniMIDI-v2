#pragma once
#include "surface.hpp"
#include <cmath>
#include <cstdint>

namespace atlas {
constexpr unsigned blocks = 3600;
struct Midi {
  unsigned cable;
  int status, data, value;
};
// A 32-step Atlas pass. Same event order and absolute 64-frame boundaries
// in the native comparator, compiled-out baseline and browser.
template <class Send> void performance(unsigned block, Send send) {
  unsigned n = block % 300, bar = block / 300;
  auto edge = [&](int k, bool on) { send(Midi{1, on ? 144 : 128, k, on ? 127 : 0}); };
  if (n == 0 || n == 210)
    for (int key : {71, 74, 78, 81, 83, 86})
      send(Midi{0, n == 0 ? 144 : 128, key, n == 0 ? int(60 + key % 42) : 0});
  if (n == 55 || n == 64) edge(98, n == 55);
  if (n == 58 || n == 68) edge(86, n == 58);
  if (n == 91 || n == 98) edge(25 - int(bar % 2), n == 91);
  if (n == 145 || n == 240) send(Midi{0, 176, 64, n == 145 ? 127 : 0});
  if (n == 130 || n == 134) edge(2 + bar % 5, n == 130);
  if (n == 175) send(Midi{0, 176, bar % 2 ? 1 : 74, int(24 + bar * 6)});
  if (n % 9 == 0) send(Midi{1, 176, 48, ((n / 9 + bar) % 2) ? 127 : 1});
  if (n % 3 == 0) {
    constexpr int steps[] = {1, 2, 3, 127, 126, 125, 1, 127};
    send(Midi{1, 176, 49, steps[(block / 3) % 8]});
  }
}
template <class Send> void choose(unsigned page, Send send) {
  for (int n : {98, 86, -98, -86, int(24 + page), -int(24 + page)})
    send(Midi{1, n > 0 ? 144 : 128, n > 0 ? n : -n, n > 0 ? 127 : 0});
}
inline void deliver(Surface &s, Midi m, unsigned block) {
  s.midi(m.cable, m.status, m.data, m.value, block * 4 / 3);
}
struct Capture {
  uint32_t hash = 2166136261u;
  unsigned nonzero = 0;
  float peak = 0;
  int16_t pcm[mm::frames]{};
  void render(mm::Station &d) {
    float out[mm::frames];
    d.synth.render(out);
    peak = 0;
    for (int i = 0; i < mm::frames; i++) {
      float x = out[i];
      if (!(x >= -1.001f && x <= 1.001f)) __builtin_trap();
      if (std::abs(x) > peak) peak = std::abs(x);
      pcm[i] = int16_t(std::lround(x * 32767));
      hash = (hash ^ uint16_t(pcm[i])) * 16777619u;
    }
    if (peak > 0) ++nonzero;
  }
};
inline bool boot(mm::Station &s) {
  s.boot(0, "/flash/atlas.lua");
  for (int i = 0; i < 5000 && s.busy(); i++)
    s.step(i);
  auto output = s.take(0);
  return !s.busy() && s.errors == 0 && !s.openMask && s.synth.live.count == 32 &&
         output.find("boot applied") != std::string::npos;
}
#ifndef __EMSCRIPTEN__
int measure(int argc, char **argv);
#endif
} // namespace atlas
