#pragma once
#include "surface.hpp"
#include <stdio.h>

namespace apc::bench {
// ASCII commands fit the existing 115200 baud UART. The clock comes from the
// fixture, keeping the 40 ms decision independent of UART and camera pauses.
struct Trial {
  Surface panel{};
  uint16_t last[lampCount]{};
  uint8_t bytes[lampCount * 3]{};
  unsigned count = 0;
  bool step(const char *line) {
    unsigned a[5]{};
    const char command = *line++;
    const unsigned size = command == 'R'   ? 3
                          : command == 'M' ? 5
                          : command == 'T' ? 1
                                           : 0;
    if (!size)
      return false;
    for (unsigned i = 0; i < size; ++i) {
      if (*line++ != ' ' || *line < '0' || *line > '9')
        return false;
      while (*line >= '0' && *line <= '9') {
        if (a[i] > 400000000)
          return false;
        a[i] = 10 * a[i] + (*line++ - '0');
      }
    }
    if (*line)
      return false;
    if (command == 'R') {
      if (a[0] > 2 || a[2] > 1 || a[1] >= (a[2] ? 40 : 10))
        return false;
      panel.start(a[0], a[1], a[2]);
      memset(last, 0, sizeof(last));
    } else {
      if (a[0] < panel.now || a[1] > 1 || a[3] > 127 || a[4] > 127 ||
          (command == 'M' && a[2] != 128 && a[2] != 144 && a[2] != 176))
        return false;
      panel.event(a[0], a[1], a[2], a[3], a[4]);
    }
    count = 0;
    for (unsigned i = 0; i < lampCount; ++i) {
      const auto code = panel.lamp(i);
      if (last[i] == code)
        continue;
      last[i] = code;
      bytes[3 * count] = code >> 8;
      bytes[3 * count + 1] = noteAt(i);
      bytes[3 * count + 2] = code & 127;
      ++count;
    }
    return true;
  }
  // Compare every reported field and every completed MIDI byte on the host.
  bool report(char *dest, size_t cap) const {
    const auto &s = panel;
    const auto &e = s.ram.editor;
    const auto &dir = s.ram.dir;
    int pos = snprintf(
        dest, cap,
        "%u %u %d %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u "
        "%u %u %u|%s|%s|",
        s.pick.page, unsigned(s.pick.selecting), s.pick.candidate,
        unsigned(e.mode), e.draft.cursor, unsigned(e.notice), s.ram.writes,
        dir.count, dir.rows[e.selected].revision, s.panelDown, s.keyCount,
        unsigned(s.keys[71]), unsigned(s.pedal), s.attacks, s.releases,
        s.pedals, s.lifts, s.launches, s.hits, s.bleed, s.blocks, s.device,
        s.main, unsigned(e.pending), unsigned(s.pick.pedal),
        unsigned(s.pick.shift), s.name(), e.draft.text);
    if (pos < 0 || size_t(pos) + count * 6 >= cap)
      return false;
    const char hex[] = "0123456789abcdef";
    for (unsigned i = 0; i < count * 3; i++) {
      dest[pos++] = hex[bytes[i] >> 4];
      dest[pos++] = hex[bytes[i] & 15];
    }
    dest[pos] = 0;
    return true;
  }
};
} // namespace apc::bench
