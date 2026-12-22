#pragma once
#include "mini/sequencer.hpp"
#include <algorithm>
#include <limits>
namespace mini::detail {
inline bool valid(int i) {
  return unsigned(i) < tracks;
}
inline bool valid(Target t) {
  return valid(t.track) && unsigned(t.slot) < slots;
}
inline bool at(const Item &a, Target t) {
  return t.track == a.track && t.slot == a.slot;
}
inline bool same(Target a, Target b) {
  return a.track == b.track && a.slot == b.slot;
}
inline bool sameNote(Midi a, Midi b) {
  return a.source == b.source && (a.status & 15) == (b.status & 15) && a.a == b.a;
}
inline bool valid(Midi m) {
  return m.status >= 128 && m.a < 128 && m.b < 128;
}
inline Time mod(Time x, Time n) {
  auto m = x % n;
  return m < 0 ? m + n : m;
}
inline uint32_t hash(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7feb352d;
  x ^= x >> 15;
  x *= 0x846ca68b;
  return x ^ (x >> 16);
}
inline Result bad() {
  return {Status::Invalid};
}
inline Result full() {
  return {Status::Full};
}
inline Time period(const Pattern &p) {
  return p.length * unit;
}
// A track advances numerator/denominator units per frame. The remainder prevents
// rounding the duration of a free loop when a beat count is assigned mid-lap.
struct Motion {
  uint64_t numerator;
  uint32_t denominator;
  Time rounded() const { return (numerator + denominator / 2) / denominator; }
};
inline Motion motion(const State &d, int tr) {
  const auto &t = d.track[tr];
  const auto &p = d.patterns[tr][t.slot];
  Motion m =
      p.freeFrames ? Motion{uint64_t(period(p)), uint32_t(p.freeFrames)} : Motion{uint64_t(d.rate), 1};
  if (t.mix.speed > 0) m.numerator *= 2;
  if (t.mix.speed < 0) m.denominator *= 2;
  return m;
}
inline bool audible(const State &d, int tr) {
  if (d.track[tr].mix.mute) return false;
  if (d.track[tr].mix.solo) return true;
  for (auto &t : d.track)
    if (t.mix.solo) return false;
  return true;
}
inline bool isReversed(const Track &t) {
  return t.mix.direction == Direction::Reverse ||
         (t.mix.direction == Direction::Pendulum && (t.lap & 1));
}
inline Midi transform(const Mix &m, Midi v) {
  if (v.on() || v.off()) v.a = std::clamp(int(v.a) + m.transpose, 0, 127);
  if (v.on()) v.b = std::clamp(v.b * m.velocity / 100, 1, 127);
  return v;
}
inline bool muted(const State &d, const Item &a) {
  return a.passIndex && d.passes[a.passIndex - 1].muted;
}
inline void linkRow(State &d, int i) {
  const auto &a = d.items[i];
  auto &tail = d.last[a.track][a.slot];
  if (tail)
    d.next[tail - 1] = i + 1;
  else
    d.first[a.track][a.slot] = i + 1;
  tail = i + 1;
  d.next[i] = 0;
}
inline void reindex(State &d) {
  for (int tr = 0; tr < tracks; tr++) {
    for (int s = 0; s < slots; s++)
      d.first[tr][s] = d.last[tr][s] = 0;
    d.track[tr].dirty = true;
  }
  for (int i = 0; i < d.used; i++)
    linkRow(d, i);
}
inline int countRows(const State &d, Target t) {
  int n = 0;
  for (int link = d.first[t.track][t.slot]; link; link = d.next[link - 1])
    ++n;
  return n;
}
inline bool validEvent(const Event &e) {
  return valid(e.midi) && e.at >= 0 && e.at < maxLength && e.gate >= 0 && e.gate <= maxLength &&
         (!e.gate || e.midi.on()) && e.chance >= 0 && e.chance <= 100 && e.repeats > 0 &&
         e.repeats <= 8 && (e.repeats == 1 || e.gate > 0) && e.every > 0 && e.every <= 64;
}
} // namespace mini::detail
