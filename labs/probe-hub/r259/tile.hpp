// R162 display-only subset, 06f5df3c. No physical adapter.
#pragma once
#include <stdint.h>

namespace lcd259 {
using Frame = uint64_t;
using Byte = uint8_t;
enum Key : Byte {
  K1 = 1,
  K2 = 2,
  K3 = 4,
  Up = 8,
  Down = 16,
  Left = 32,
  Right = 64,
  Center = 128
};
enum View : Byte { Play, Channel, Steps, Overview };
struct State {
  // Set by the player. Step is the applied head, independent of the edit
  // cursor.
  bool sound = false, running = false, panic = false;
  Byte step = 0, lane = 0, clip = 0, steps = 32;
  uint16_t bpm = 120;
  uint32_t hits = 0;
  uint16_t routes[16]{}; // bit i = cable i+1, 0 = disconnected
  uint16_t enabled = 0;
  // Admission failure or player status in short uppercase ASCII.
  char message[19]{};
};
struct Screen {
  State state;
  View view;
  Byte channel, note, cursor, first, pressed;
  bool held;
};

// R95 5x7 digits and capitals from src/panel.hpp. Each byte is one column.
constexpr uint8_t glyphs[][5] = {
    {62, 81, 73, 69, 62},  {0, 66, 127, 64, 0},   {98, 81, 73, 73, 70},
    {34, 65, 73, 73, 54},  {24, 20, 18, 127, 16}, {39, 69, 69, 69, 57},
    {60, 74, 73, 73, 48},  {1, 113, 9, 5, 3},     {54, 73, 73, 73, 54},
    {6, 73, 73, 41, 30},   {126, 9, 9, 9, 126},   {127, 73, 73, 73, 54},
    {62, 65, 65, 65, 34},  {127, 65, 65, 34, 28}, {127, 73, 73, 73, 65},
    {127, 9, 9, 9, 1},     {62, 65, 73, 73, 122}, {127, 8, 8, 8, 127},
    {0, 65, 127, 65, 0},   {32, 64, 65, 63, 1},   {127, 8, 20, 34, 65},
    {127, 64, 64, 64, 64}, {127, 2, 12, 2, 127},  {127, 4, 8, 16, 127},
    {62, 65, 65, 65, 62},  {127, 9, 9, 9, 6},     {62, 65, 81, 33, 94},
    {127, 9, 25, 41, 70},  {38, 73, 73, 73, 50},  {1, 1, 127, 1, 1},
    {63, 64, 64, 64, 63},  {31, 32, 64, 32, 31},  {127, 32, 24, 32, 127},
    {99, 20, 8, 20, 99},   {3, 4, 120, 4, 3},     {97, 81, 73, 69, 67}};
static constexpr uint8_t plus[5] = {8, 8, 62, 8, 8}, dash[5] = {8, 8, 8, 8, 8},
                         space[5] = {};
inline const uint8_t *glyph(char c) {
  if (c >= '0' && c <= '9')
    return glyphs[c - '0'];
  if (c >= 'A' && c <= 'Z')
    return glyphs[c - 'A' + 10];
  return c == '+' ? plus : c == '-' ? dash : space;
}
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
           !s.sound && play ? "1 ENABLE PART"
           : !targets       ? "NO ROUTE"
           : !enabled       ? "PART OFF"
           : v.held         ? "HELD"
           : play           ? "PRESS TO TRIGGER"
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
      for (unsigned i = 0; i < 18; i++)
        msg[i] = s.message[i];
      text(18, 187, msg, 1, amber);
    } else
      text(18, 187,
           v.view == Play      ? "L R NOTE    UP DOWN VIEW"
           : v.view == Channel ? "L R CHANNEL    UP DOWN VIEW"
           : s.running         ? "FOLLOW    PRESS TO EDIT"
                               : "L R STEP    PRESS TO EDIT",
           1, paper);
    text(12, 218, s.sound ? "1 MUTE" : "1 PART", 1, accent);
    text(94, 218, s.running ? "2 STOP" : "2 PLAY", 1, paper);
    text(186, 218, "3 PANIC", 1, rose);
  }
};
} // namespace lcd259
