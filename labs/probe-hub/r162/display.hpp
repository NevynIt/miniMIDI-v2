#pragma once
#include "font.hpp"
#include <cstring>

namespace hat {
struct Tile {
  static constexpr int rows = 4;
  Byte rgb[rows * 240 * 2];
  int top;
  using Color = uint16_t;
  static constexpr Color ink = 0x0884, paper = 0xf7de, muted = 0x9517,
                         mint = 0x4f95, slate = 0x19a8, amber = 0xfde9,
                         rose = 0xfb0c;
  void box(int x, int y, int w, int h, Color c) {
    if (y >= top + rows || y + h <= top)
      return;
    for (int j = top; j < top + rows; j++)
      if (j >= y && j < y + h)
        for (int i = x; i < x + w && i < 240; i++)
          if (i >= 0) {
            unsigned k = ((j - top) * 240 + i) * 2;
            rgb[k] = Byte(c >> 8);
            rgb[k + 1] = Byte(c);
          }
  }
  void text(int x, int y, const char *s, int scale, Color color) {
    if (y >= top + rows || y + scale * 7 <= top)
      return;
    for (; x + scale * 5 <= 240 && *s; x += scale * 6, ++s) {
      const auto *g = glyph(*s);
      for (int i = 0; i < 5; i++)
        for (int j = 0; j < 7; j++)
          if (g[i] >> j & 1)
            box(x + i * scale, y + j * scale, scale, scale, color);
    }
  }
  void num(int x, int y, unsigned n, int scale, Color color, int digits = 2) {
    char b[4] = {};
    for (int i = digits; i--; n /= 10)
      b[i] = char('0' + n % 10);
    text(x, y, b, scale, color);
  }
  void paint(int y, const Screen &v) {
    top = y;
    const State &s = v.state;
    box(0, y, 240, rows, ink);
    text(12, 12, "MINIMIDI", 2, paper);
    num(121, 15, s.bpm, 1, muted, 3);
    text(145, 15, "BPM", 1, muted);
    Color accent = s.panic ? rose : s.sound ? mint : amber;
    box(177, 8, 51, 21, accent);
    text(188, 15, s.panic ? "PANIC" : s.sound ? " LIVE" : " MUTE", 1, ink);
    for (int i = 0; i < 4; i++)
      box(12 + 55 * i, 38, 51, 3, v.view == i ? mint : slate);
    static const char *names[] = {"PLAY", "CHANNEL", "STEPS", "PATTERN"};
    text(12, 54, names[v.view], 2, mint);
    text(168, 57, s.running ? "PLAYING" : "STOPPED", 1, muted);
    if (v.view == Play || v.view == Channel) {
      bool play = v.view == Play;
      uint16_t targets = s.routes[v.channel];
      unsigned enabled = targets & s.enabled;
      text(13, 86, play ? "MIDI NOTE" : "MIDI CHANNEL", 1, muted);
      num(12, 101, play ? v.note : v.channel + 1, 6, v.held ? amber : paper,
          play ? 3 : 2);
      text(150, 86, play ? "CHANNEL" : "CABLES", 1, muted);
      if (play)
        num(150, 104, v.channel + 1, 4, mint);
      else
        for (int i = 0; i < 16; i++)
          box(150 + i % 8 * 10, 105 + i / 8 * 16, 7, 12,
              (enabled >> i & 1)   ? mint
              : (targets >> i & 1) ? amber
                                   : slate);
      text(13, 159,
           !s.sound && play ? "1 ENABLE SOUND"
           : !targets       ? "NO ROUTE"
           : !enabled       ? "PART OFF"
           : v.held         ? "HELD"
           : play           ? "PRESS TO PLAY"
                            : "SELECT ON LEFT OR RIGHT",
           1, enabled ? mint : amber);
      if (play)
        for (int i = 0; i < 12; i++)
          box(123 + i * 9, 155, 7, 15, v.note % 12 == i ? amber : slate);
    } else {
      text(12, 83, "PART", 1, muted);
      num(44, 83, s.lane + 1, 1, paper);
      text(78, 83, "BEAT", 1, muted);
      num(110, 83, v.cursor / 4 + 1, 1, mint);
      text(150, 83, "STEP", 1, muted);
      num(182, 83, v.cursor + 1, 1, paper);
      bool full = v.view == Overview;
      for (int i = 0; i < (full ? 32 : 4); i++) {
        int pos = i + v.first;
        int x = 12 + (full ? i % 8 * 27 : i * 55),
            yy = 101 + (full ? i / 8 * 18 : 0);
        if (pos >= s.steps || s.steps > 32)
          continue;
        bool hit = (s.hits >> pos) & 1, active = pos == v.cursor;
        box(x, yy, full ? 23 : 51, full ? 14 : 69,
            active ? amber
            : hit  ? mint
                   : slate);
        if (!full)
          num(x + 9, yy + 17, pos + 1, 3, active || hit ? ink : paper);
        if (hit)
          box(x + 5, yy + (full ? 5 : 53), full ? 13 : 41, 4, ink);
      }
    }
    box(12, 180, 216, 22, slate);
    if (s.message[0]) {
      char msg[19] = {};
      std::memcpy(msg, s.message, 18);
      text(18, 187, msg, 1, amber);
    } else
      text(18, 187,
           v.view == Play      ? "L R NOTE    UP DOWN VIEW"
           : v.view == Channel ? "L R CHANNEL    UP DOWN VIEW"
           : s.running         ? "FOLLOW    PRESS TO EDIT"
                               : "L R STEP    PRESS TO EDIT",
           1, paper);
    text(12, 218, s.sound ? "1 MUTE" : "1 SOUND", 1, accent);
    text(94, 218, s.running ? "2 STOP" : "2 PLAY", 1, paper);
    text(186, 218, "3 PANIC", 1, rose);
  }
};

// Transport writes one complete command plus data. No framebuffer or sleeping
// reset delays. Call from foreground, independently of audio render timing.
template <class Bus> struct Display {
  Tile tile{};
  Screen painting{}, last{};
  unsigned row = 0, phase = 0;
  uint32_t due = 0;
  bool valid = false;
  static bool same(const Screen &a, const Screen &b) {
    const auto &s = a.state, &t = b.state;
    return a.view == b.view && a.channel == b.channel && a.note == b.note &&
           a.cursor == b.cursor && a.first == b.first && a.held == b.held &&
           s.sound == t.sound && s.running == t.running && s.panic == t.panic &&
           s.steps == t.steps && s.lane == t.lane && s.bpm == t.bpm &&
           s.hits == t.hits && s.enabled == t.enabled &&
           s.routes[a.channel] == t.routes[b.channel] &&
           !std::memcmp(s.message, t.message, sizeof s.message);
  }
  bool poll(Bus &b, uint32_t ms, const Screen &next) {
    if (phase < 5 && phase && int32_t(ms - due) < 0)
      return true;
    switch (phase) {
    case 0:
      phase++;
      due = ms + 120;
      return b.reset(true);
    case 1:
      phase++;
      due = ms + 120;
      return b.reset(false);
    case 2:
      phase++;
      due = ms + 120;
      return b.reset(true);
    case 3:
      phase++;
      due = ms + 150;
      return b.command(0x11, nullptr, 0);
    case 4: {
      Byte orientation = 0x70, format = 0x05;
      phase++;
      return b.command(0x36, &orientation, 1) && b.command(0x3a, &format, 1) &&
             b.command(0x21, nullptr, 0) && b.command(0x29, nullptr, 0);
    }
    }
    if (!row) {
      if (valid && same(next, last))
        return true;
      painting = next;
    }
    tile.paint(row, painting);
    Byte x[] = {0, 0, 0, 239},
         y[] = {0, Byte(row), 0, Byte(row + Tile::rows - 1)};
    if (!b.command(0x2a, x, 4) || !b.command(0x2b, y, 4) ||
        !b.command(0x2c, tile.rgb, sizeof tile.rgb))
      return false;
    row += Tile::rows;
    if (row == 240) {
      row = 0;
      last = painting;
      if (!valid && !b.light(true))
        return false;
      valid = true;
    }
    return true;
  }
};
} // namespace hat
