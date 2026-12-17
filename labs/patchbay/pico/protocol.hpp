#pragma once
#include "ferry.hpp"
#include "command.hpp"
#include <initializer_list>

namespace ferry {
inline bool keyCommand(const char *line, Event &event) {
  unsigned a[3]{};
  if (!mm::match(line, "key", a, 3) || a[0] < 1 || a[0] > 2 || a[1] > 127 || a[2] > 127)
    return false;
  event = {0, uint8_t(a[2] ? 0x9f : 0x8f), uint8_t(a[1]), uint8_t(a[2]), uint8_t(a[0] - 1)};
  return true;
}
struct Snapshot {
  ferry::Status show{};
  uint32_t blocks = 0, late = 0, worst = 0, over = 0, under = 0, lost = 0, faults = 0;
};

constexpr unsigned replySize = 480;
inline unsigned statusLine(char (&line)[replySize], const Snapshot &snapshot, uint32_t usbDrops = 0,
                           uint32_t usbUnder = 0, uint32_t usbOver = 0, uint32_t streams = 0,
                           uint32_t usbBad = 0) {
  const auto &s = snapshot.show;
  // Decimal-only status, with a bound on the space used by every field.
  unsigned pos = 0;
  auto add = [&](char c) {
    if (pos < sizeof line)
      line[pos++] = c;
  };
  auto field = [&](const char *name, std::initializer_list<uint32_t> list) {
    add(pos ? ',' : '{');
    add('"');
    while (*name)
      add(*name++);
    add('"');
    add(':');
    add('[');
    bool comma = false;
    for (auto value : list) {
      if (comma)
        add(',');
      char buf[10];
      unsigned n = 0;
      do {
        buf[n++] = '0' + value % 10;
        value /= 10;
      } while (value);
      while (n)
        add(buf[--n]);
      comma = true;
    }
    add(']');
  };
  const auto &m = s.map.midi;
  const auto &a = s.map.audio;
  field("ferry", {s.scene, s.tour, s.playing, s.muted, s.position, s.map.mix, s.map.fifth,
                  s.delayed, s.revision});
  field("midi", {m[0], m[1], m[2], m[3], m[4], m[5]});
  field("audio", {a[0], a[1], a[2], a[3], a[4], a[5], a[6]});
  field("levels", {s.levelL, s.levelR});
  field("clock", {snapshot.blocks, snapshot.late, snapshot.worst, snapshot.faults + s.errors,
                  snapshot.lost + s.dropped + usbDrops, usbUnder + snapshot.under,
                  usbOver + snapshot.over, streams, usbBad});
  add('}');
  add('\n');

  return pos < sizeof line ? pos : 0;
}
} // namespace ferry
