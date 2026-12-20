#pragma once
#include "live.hpp"
#include <cassert>
#include <string>

namespace r18 {
constexpr const char *presets[] = {
#include "sources.inc"
};
constexpr E events[] = {
#include "score.inc"
};
constexpr unsigned Start = 264000, Cue = 288000, Period = 153600, Delay = 12032;
inline std::string compile(const char *src, unsigned slot, band::Transfer &result) {
  result = {};
  auto p = dsp::assemble(src);
  if (!p)
    return p.error;
  auto bytes = dsp::save(p.program);
  if (!result.begin(slot, bytes.size()))
    return "Studio accepts up to 2048 bytes";
  constexpr char hex[] = "0123456789abcdef";
  for (unsigned i = 0; i < bytes.size();) {
    auto part = std::to_string(i) + " ";
    auto limit = std::min<unsigned>(bytes.size(), i + 32);
    while (i < limit) {
      auto a = bytes[i++];
      part += hex[a >> 4];
      part += hex[a & 15];
    }
    if (!result.append(part.c_str()))
      return "Bad transfer offset or payload";
  }
  return {};
}
inline uint32_t tag(const band::Transfer &t) {
  if (t.size < 4 || t.size != t.expected)
    return 0;
  auto p = t.bytes + t.size - 4;
  return p[0] | unsigned(p[1]) << 8 | unsigned(p[2]) << 16 | unsigned(p[3]) << 24;
}
struct Host {
  dsp::Rack rack;
  studio::Fx fx;
  uint32_t ids[2]{};
  std::unique_ptr<Live> live;
  Host() {
    band::Transfer t;
    if (!emptyBank(rack) || !compile(presets[0], 1, t).empty() || !bind(rack, fx, t, ids[0]) ||
        !compile(presets[2], 4, t).empty() || !bind(rack, fx, t, ids[1]))
      std::abort();
    rack.reset();
    live = std::make_unique<Live>(rack, fx, ids[0], ids[1]);
  }
};
// USB input is a test double. Keep score offsets within each 64-frame render.
struct List {
  E notes[32]{};
  unsigned n = 0;
  void add(E note) {
    if (n < std::size(notes))
      notes[n++] = note;
  }
  void score(unsigned frame) {
    unsigned local = Start + (frame - Start) % Period;
    for (auto e : events)
      if (unsigned(e.frame) - local < N) {
        e.frame -= int(local);
        add(e);
      }
  }
  void held(unsigned frame) {
    if (frame == Start)
      score(frame);
    if (frame == Cue - 128)
      add({0, E::CC, 1, 1, 64, 127});
    if (frame == Cue - 64)
      add({0, E::Off, 1, 1, 57, 0});
    if (frame == Cue + Delay)
      add({0, E::On, 1, 1, 72, 100});
    if (frame == Cue + 2 * Delay) {
      for (int key : {60, 64, 72})
        add({0, E::Off, 1, 1, key, 0});
      add({0, E::CC, 1, 1, 64, 0});
    }
  }
  std::span<const E> span() const { return {notes, n}; }
};
} // namespace r18
