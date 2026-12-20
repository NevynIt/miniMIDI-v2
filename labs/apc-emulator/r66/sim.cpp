// R66 only. A simulated catalog held in the local session. Firmware replaces
// apply() with the Object Store transaction and supplies its own directory.
#include "oled.hpp"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define PANEL_API extern "C" EMSCRIPTEN_KEEPALIVE
#else
#define PANEL_API extern "C"
#endif

namespace {
using namespace apc::files;
struct Rehearsal {
  Directory dir{
      {{"NIGHT 8", 1, 125, 88}, {"B-SIDE", 1, 104, 75}, {"Echo 5", 1, 112, 62}}, 3, 1, 0, true};
  Editor editor{};
  Screen oled{};
  unsigned writes = 0, marks = 0;
  bool fail = false;

  void apply(const Request &req, int bpm, int main) {
    if (req.action == Action::None)
      return;
    if (!dir.present || req.generation != dir.generation) {
      editor.invalidate(Notice::Changed);
      return;
    }
    if (fail) {
      fail = false;
      editor.invalidate(Notice::Failed);
      return;
    }
    if (req.action == Action::Boot) {
      dir.boot = editor.target;
      ++marks;
      editor.enter(Mode::Browse, Notice::Marked);
    } else {
      const bool replace = req.action == Action::Replace;
      int dest = replace ? editor.target : int(dir.count++);
      auto &row = dir.rows[dest];
      strcpy(row.name, req.name);
      ++row.revision;
      row.bpm = bpm;
      row.main = main;
      ++writes;
      editor.selected = dest;
      editor.enter(Mode::Browse, replace ? Notice::Replaced : Notice::Saved);
    }
    ++dir.generation;
  }
};
Rehearsal rehearsal;
} // namespace

PANEL_API int fileShortcut(int shifted, int n) { return shortcut(shifted != 0, unsigned(n)); }
PANEL_API int fileChar(int note) { return unsigned(note) < 40 ? layout[note] : 0; }

// Values are panel notes, signed relative ticks or a boolean. The caller
// filters repeated presses, owns releases and never passes keybed notes here.
PANEL_API void fileEvent(int command, int value, int bpm, int main) {
  auto &r = rehearsal;
  auto &e = r.editor;
  auto &dir = r.dir;
  switch (command) {
  case 0:
    e.enter(Mode::Closed);
    break;
  case 1:
    e.toggle();
    break;
  case 2:
    e.down(unsigned(value), dir);
    break;
  case 3:
  case 4:
    r.apply(e.up(unsigned(value), command == 4, dir), bpm, main);
    break;
  case 5:
    if (value >= -63 && value <= 63)
      e.turn(value, dir);
    break;
  case 6:
    if (dir.present != bool(value)) {
      dir.present = bool(value);
      ++dir.generation;
      e.invalidate(dir.present ? Notice::Changed : Notice::Missing);
    }
    break;
  case 7:
    r.fail = bool(value);
    break;
  default:
    return;
  }
  r.oled.draw(e, dir);
}
PANEL_API const uint8_t *filePixels() { return &rehearsal.oled.bytes[0][0]; }
PANEL_API const char *fileText(int i) {
  if (i < 0)
    return rehearsal.editor.draft.text;
  if (i < 4)
    return rehearsal.oled.lines[i];
  return unsigned(i - 4) < rehearsal.dir.count ? rehearsal.dir.rows[i - 4].name : "";
}
PANEL_API int fileField(int i) {
  const auto &r = rehearsal;
  const auto &e = r.editor;
  switch (i) {
  case 0:
    return int(e.mode);
  case 1:
    return int(e.notice);
  case 2:
    return int(e.draft.cursor);
  case 3:
    return e.selected;
  case 4:
    return e.confirmKey();
  case 5:
    return r.dir.present;
  case 6:
    return r.dir.boot;
  case 7:
    return int(r.dir.count);
  case 8:
    return int(r.writes);
  case 9:
    return int(r.marks);
  case 10:
    return r.fail;
  case 11:
    return e.pending;
  case 12:
    return maxName;
  default:
    return -1;
  }
}
PANEL_API int fileRow(int row, int field) {
  if (unsigned(row) >= rehearsal.dir.count)
    return -1;
  const auto &entry = rehearsal.dir.rows[row];
  return field == 0 ? int(entry.revision) : field == 1 ? entry.bpm : entry.main;
}
