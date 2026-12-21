#pragma once
#include <cstdint>

// R106 "Two bars clear". Data only, with one optional adapter for a fresh
// APC Live Panel. No transport, filesystem, heap or device dependencies.
namespace r106 {
using Byte = std::uint8_t;
using Frame = std::uint32_t;
inline constexpr Frame rate = 48000, step = 6000, bar = 16 * step;
inline constexpr Frame cut = 4 * bar, back = 6 * bar, stop = 8 * bar;
inline constexpr int reed = 2, spare = 4; // E, zero based
struct Gesture {
  Frame frame; // From the first downbeat. Array index breaks ties.
  Byte cable, status, a, b;
};
constexpr Gesture press(Frame f, Byte n) {
  return {f, 1, 0x90, n, 127};
}
constexpr Gesture lift(Frame f, Byte n) {
  return {f, 1, 0x80, n, 0};
}
constexpr Gesture key(Frame f, Byte n, Byte velocity) {
  return {f, 0, Byte(velocity ? 0x90 : 0x80), n, velocity};
}
constexpr Gesture turn(Frame f, int delta) {
  return {f, 1, 0xb0, 48, Byte(delta & 127)};
}
constexpr Gesture pedal(Frame f, Byte value) {
  return {f, 0, 0xb0, 64, value};
}

inline constexpr Gesture events[] = {
    // Shift tap, Voice, Reed. Play before Record. Fresh Live auto-arms the focus.
    press(0, 98),
    lift(0, 98),
    press(0, 38),
    lift(0, 38),
    press(0, 34),
    lift(0, 34),
    press(0, 91),
    lift(0, 91),
    press(0, 93),
    lift(0, 93),
    // Play just behind the grid. Closing Record takes another press.
    key(48, 62, 32),
    key(6048, 62, 0),
    key(30048, 65, 64),
    key(36048, 65, 0),
    key(96048, 69, 96),
    key(102048, 69, 0),
    key(138048, 72, 127),
    key(144048, 72, 0),
    press(168000, 93),
    lift(168048, 93),
    // Listen through one wrap, opening Tone with relative encoder 1.
    turn(198000, -14),
    turn(222000, 4),
    turn(246000, 4),
    turn(270000, 4),
    turn(294000, 4),
    turn(318000, 4),
    turn(330000, 4),
    // Clip Stop mode. A blank scene cell would leave the old clip playing.
    press(336000, 64),
    lift(336048, 64),
    press(342000, 65),
    lift(342048, 65),
    turn(354000, 4),
    press(528000, 64),
    lift(528048, 64),
    press(534000, 65),
    lift(534048, 65),
    // Live Dm7 across bar eight. A4 and C5 also play from the recorded clip.
    key(666000, 62, 68),
    key(666000, 65, 72),
    key(666000, 69, 76),
    key(666000, 72, 80),
    pedal(672048, 127),
    key(684048, 62, 0),
    key(684048, 65, 0),
    key(684048, 69, 0),
    key(684048, 72, 0),
    pedal(756000, 0),
    press(stop, 81),
    lift(stop, 81),
};
inline constexpr unsigned count = sizeof events / sizeof *events;
constexpr bool valid() {
  unsigned batch = 0;
  for (unsigned i = 0; i < count; ++i) {
    auto g = events[i];
    if (g.frame % 48 || (i && g.frame < events[i - 1].frame)) return false;
    if (i && g.frame != events[i - 1].frame) batch = 0;
    if (++batch > 16 || g.cable > 1 || g.a > 127 || g.b > 127) return false;
  }
  return events[count - 1].frame == stop;
}
static_assert(valid(), "Keep the original order and fit one R96 Replay quota per block");

// Once, while stopped, on an isolated, newly initialized factory Panel.
// Live will not launch an empty clip from Scenes. Reserve E in RAM before
// playing. Never reset an active player, clear Panic or overwrite an old take.
template <class Panel> bool prepare(Panel &p) {
  auto &m = p.m;
  const auto tr = m.seq.transport();
  if (tr.playing || tr.paused || m.panic || m.recording || m.armed || m.queued || p.shift || p.mode ||
      p.hasNotes(reed, spare))
    return false;
  m.song.tempo = 120;
  m.seq.tempo(120000);
  m.launch(reed, spare, true);
  m.song.slot[reed] = spare;
  p.focus(reed);
  return m.seq.head(reed).slot == spare && m.seq.head(reed).enabled;
}

// Call before rendering the block beginning at 'frame'. For widths other
// than 48, split at nextFrame(). False means late or refused. Abort the
// rehearsal on failure. Never chase events or retry a stale Play.
struct Cursor {
  unsigned index = 0;
  bool done() const { return index == count; }
  Frame nextFrame() const { return done() ? UINT32_MAX : events[index].frame; }
  template <class Send> bool dispatch(Frame frame, Send send) {
    if (nextFrame() < frame) return false;
    while (!done() && nextFrame() == frame) {
      if (!send(events[index])) return false;
      ++index;
    }
    return true;
  }
};
} // namespace r106
