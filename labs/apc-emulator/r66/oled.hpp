#pragma once
#include "files.hpp"

namespace apc::files {
// Retain Probe Hub's 5 x 7 glyphs from labs/probe-hub/src/panel.hpp. The
// framebuffer is independent of PIO and I2C. Columns use the SSD1306 page order.
struct Screen {
  uint8_t bytes[8][128]{};
  char lines[4][maxName + 1]{};

  static uint8_t glyph(char ch, unsigned column) {
    static constexpr uint8_t font[][5] = {
        {62, 81, 73, 69, 62},   {0, 66, 127, 64, 0},   {98, 81, 73, 73, 70},  {34, 65, 73, 73, 54},
        {24, 20, 18, 127, 16},  {39, 69, 69, 69, 57},  {60, 74, 73, 73, 48},  {1, 113, 9, 5, 3},
        {54, 73, 73, 73, 54},   {6, 73, 73, 41, 30},   {126, 9, 9, 9, 126},   {127, 73, 73, 73, 54},
        {62, 65, 65, 65, 34},   {127, 65, 65, 34, 28}, {127, 73, 73, 73, 65}, {127, 9, 9, 9, 1},
        {62, 65, 73, 73, 122},  {127, 8, 8, 8, 127},   {0, 65, 127, 65, 0},   {32, 64, 65, 63, 1},
        {127, 8, 20, 34, 65},   {127, 64, 64, 64, 64}, {127, 2, 12, 2, 127},  {127, 4, 8, 16, 127},
        {62, 65, 65, 65, 62},   {127, 9, 9, 9, 6},     {62, 65, 81, 33, 94},  {127, 9, 25, 41, 70},
        {38, 73, 73, 73, 50},   {1, 1, 127, 1, 1},     {63, 64, 64, 64, 63},  {31, 32, 64, 32, 31},
        {127, 32, 24, 32, 127}, {99, 20, 8, 20, 99},   {3, 4, 120, 4, 3},     {97, 81, 73, 69, 67},
        {8, 8, 8, 8, 8},        {64, 32, 8, 2, 1},     {0, 6, 9, 9, 6},       {0, 0, 95, 0, 0},
        {2, 1, 81, 9, 6},       {0, 0, 36, 0, 0},      {0, 48, 48, 0, 0},     {0, 0, 127, 0, 0},
        {56, 68, 68, 68, 32},   {127, 8, 4, 4, 120},   {56, 68, 68, 68, 56}};
    constexpr char chars[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-/*!?:.|cho";
    static_assert(sizeof(chars) - 1 == sizeof(font) / sizeof(font[0]));
    if (ch == ' ' || !ch)
      return 0;
    const char *p = strchr(chars, ch);
    return font[p ? unsigned(p - chars) : 40][column];
  }
  void dot(int x, int y) {
    if (unsigned(x) < 128 && unsigned(y) < 64)
      bytes[y >> 3][x] |= uint8_t(1u << (y & 7));
  }
  void text(const char *line, int x, int y, int scale = 1, int count = 20) {
    for (; *line && count-- > 0; ++line, x += scale * 6) {
      for (int c = 0; c < 5; ++c) {
        unsigned bits = glyph(*line, c);
        for (int b = 0; b < 7; ++b)
          if (bits & (1u << b))
            for (int i = 0; i < scale; ++i)
              for (int j = 0; j < scale; ++j)
                dot(x + c * scale + i, y + b * scale + j);
      }
    }
  }
  void paint(int cursor) {
    memset(bytes, 0, sizeof bytes);
    text(lines[0], 4, 1);
    for (int i = 4; i < 124; ++i)
      dot(i, 11);
    const auto n = strlen(lines[1]);
    const int scale = n <= 10 ? 2 : 1;
    const bool wrap = n > 20;
    const int y = wrap ? 15 : scale == 1 ? 21 : 17;
    text(lines[1], 4, y, scale);
    if (wrap)
      text(lines[1] + 20, 4, 26);
    if (cursor >= 0) {
      const bool second = wrap && cursor >= 20;
      const int cx = 4 + (cursor - (second ? 20 : 0)) * 6 * scale;
      const int cy = second ? 26 : y;
      for (int i = -1; i <= scale * 7; ++i)
        dot(cx - 1, cy + i);
      for (int i = 0; i < 5 * scale && cx + i < 128; ++i)
        dot(cx + i, cy + scale * 7 + 1);
    }
    text(lines[2], 4, 40);
    text(lines[3], 4, 54);
  }
  void draw(const Editor &e, const Directory &dir) {
    static constexpr const char *modes[] = {"CLOSED",    "FILES",    "SAVE AS",
                                            "SAVE NEW?", "REPLACE?", "USE AT BOOT?"};
    static constexpr const char *notices[] = {"",
                                              "ENTER A NAME",
                                              "NO OUTER SPACES",
                                              "RESERVED NAME",
                                              "24 CHARACTERS MAX",
                                              "NO CARD",
                                              "DIRECTORY FULL",
                                              "CHANGED - CHECK NAME",
                                              "SAVE FAILED - RETRY",
                                              "SAVED",
                                              "REPLACED",
                                              "BOOT CHOICE SAVED"};
    const bool browse = e.mode == Mode::Browse;
    const bool edit = e.mode == Mode::Edit;
    const bool boot = e.mode == Mode::Boot;
    const bool replace = e.mode == Mode::Replace;
    const char *title = modes[unsigned(e.mode)];
    if (browse && !dir.present)
      title = "FILES - NO CARD";
    memset(lines, 0, sizeof lines);
    strcpy(lines[0], title);
    if (edit || (browse && dir.present)) {
      const unsigned pos =
          browse ? (dir.count ? unsigned(e.selected) + 1 : 0) : unsigned(strlen(e.draft.text));
      unsigned total = browse ? dir.count : maxName;
      memset(lines[0] + strlen(title), ' ', 15 - strlen(title));
      lines[0][15] = char('0' + pos / 10);
      lines[0][16] = char('0' + pos % 10);
      lines[0][17] = '/';
      lines[0][18] = char('0' + total / 10);
      lines[0][19] = char('0' + total % 10);
    }
    const int item = browse ? e.selected : e.target;
    const char *name = browse && !dir.present       ? "NO CARD"
                       : unsigned(item) < dir.count ? dir.rows[item].name
                       : browse                     ? "EMPTY"
                                                    : e.draft.text;
    strcpy(lines[1], name);
    const char *hint = browse ? (dir.present && item == dir.boot ? "K1 BROWSE / BOOT" : "K1 BROWSE")
                       : edit ? "K1 CURSOR / DEL"
                       : boot ? "T3 SET BOOT"
                       : replace ? "EXISTS - T2 REPLACE"
                                 : "T1 SAVE TO CARD";
    if (e.notice != Notice::None)
      hint = notices[unsigned(e.notice)];
    strcpy(lines[2], hint);
    strcpy(lines[3], browse ? "SAVE AS / ESC EXIT"
                     : edit ? "OK PREVIEW / ESC"
                     : boot ? "ESC CANCEL"
                            : "ESC BACK TO NAME");
    paint(edit ? int(e.draft.cursor) : -1);
  }
};
} // namespace apc::files
