#pragma once
#include "files.hpp"

// Disposable R66 directory, shared by the OLED simulation and silent R85.
// No card, filesystem or persistence.
namespace apc::files {
struct RamCatalog {
  Directory dir{
      {{"NIGHT 8", 1, 125, 88}, {"B-SIDE", 1, 104, 75}, {"Echo 5", 1, 112, 62}}, 3, 1, 0, true};
  Editor editor{};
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
} // namespace apc::files
