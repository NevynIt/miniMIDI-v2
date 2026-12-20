#pragma once
#include "mini/retrospective.hpp"

// Silent test destinations. One value snapshot per boundary. No synthesis,
// external routing, device I/O, clock, files or allocations here.
namespace afterimage {
using namespace mini;
struct Rack {
  int bpm = 120000, instrument = 10, effect = 20, group = 0;
  int pc[2] = {-1, -1}, cc74[2] = {-1, -1};
  int pan = 0, colour = 2400, feedback = 4200, knob = -1, pedal = 0;
  HeldKeys<16> keys;
  HeldKeys<8> guests[2];

  bool complete() const { return keys.complete && guests[0].complete && guests[1].complete; }

  // The R05 sweep-1 fixture uses nearest integer, ties away from zero.
  static int scale(int x, int length, int lo, int hi) {
    const auto n = (length - x) * lo + x * hi;
    return (n + (n < 0 ? -length / 2 : length / 2)) / length;
  }
  void sweep(int x) {
    pan = x;
    colour = scale(x + 10000, 20000, 400, 4400);
    feedback = scale(x + 10000, 20000, 7200, 1200);
  }
  void accept(const Gesture &g) {
    if (g.direct) {
      switch (g.kind) {
      case CueKind::Tempo:
        bpm = g.value;
        break;
      case CueKind::Instrument:
        if (g.target == 1) instrument = g.value;
        break;
      case CueKind::Effect:
        if (g.target == 1) effect = g.value;
        break;
      case CueKind::Routes:
        if (g.target == 1 && unsigned(g.value) < 2) group = g.value;
        break;
      case CueKind::Parameter:
        if (g.target == 1) sweep(g.value);
        if (g.target == 2) colour = scale(g.value + 10000, 20000, 0, 4800);
        break;
      }
      return;
    }
    keys.observe(g);
    if (g.track != 0 || g.port == Port::Cue) return;
    guests[group].observe(g);
    const auto &m = g.message;
    if ((m.status & 240) == 192) pc[group] = m.a;
    if ((m.status & 240) != 176) return;
    if (m.a == 74) {
      cc74[group] = m.b;
      colour = scale(m.b, 127, 0, 4800);
    }
    if (m.a == 1) {
      knob = m.b;
      sweep(scale(knob, 127, -10000, 10000));
    }
    if (m.a == 64) pedal = m.b;
  }
};
constexpr size_t capacity = 64;
using Tape = Take<capacity>;
using History = Retrospective<Rack, capacity>;
} // namespace afterimage
