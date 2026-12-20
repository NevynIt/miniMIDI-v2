#pragma once
#include <stdint.h>
#include <string.h>

// The editor owns no filesystem, MIDI port, display driver or music clock.
// An owner supplies a directory snapshot and receives a typed request only
// after a second, distinct gesture. Pad numbers here are mk2 MIDI notes.
namespace apc::files {
constexpr unsigned maxName = 24, capacity = 12;
constexpr uint8_t escape = 13, del = 15, ok = 7, saveAs = 32, useAtBoot = 39;
constexpr uint8_t shift = 98, track8 = 71, k1 = 48;
constexpr bool shortcut(bool shifted, unsigned note) { return shifted && note == track8; }
constexpr char layout[] = "UVWXYZ \r"
                          "PQRST\0330\b"
                          "KLMNO789"
                          "FGHIJ456"
                          "ABCDE123";
static_assert(sizeof(layout) == 41 && layout[escape] == 27 && layout[del] == 8 && layout[ok] == 13);

struct Name {
  char text[maxName + 1]{};
  unsigned cursor = 0;
  void move(int delta) {
    const int end = int(strlen(text));
    const int at = int(cursor) + delta;
    cursor = unsigned(at < 0 ? 0 : at > end ? end : at);
  }
  bool insert(char c) {
    const unsigned n = unsigned(strlen(text));
    if (n == maxName)
      return false;
    memmove(text + cursor + 1, text + cursor, n - cursor + 1);
    text[cursor++] = c;
    return true;
  }
  void erase() {
    if (!cursor)
      return;
    memmove(text + cursor - 1, text + cursor, strlen(text + cursor) + 1);
    --cursor;
  }
};

enum class Mode { Closed, Browse, Edit, Save, Replace, Boot };
enum class Notice {
  None,
  Empty,
  Spaces,
  Reserved,
  Long,
  Missing,
  Full,
  Changed,
  Failed,
  Saved,
  Replaced,
  Marked
};
enum class Action { None, Save, Replace, Boot };

struct Entry {
  char name[maxName + 1];
  unsigned revision;
  int bpm, main;
};
struct Directory {
  Entry rows[capacity]{};
  unsigned count = 0, generation = 0;
  int boot = -1;
  bool present = true;

  int find(const char *candidate) const {
    // Match the ASCII pad alphabet without changing existing spellings.
    for (unsigned i = 0; i < count; ++i) {
      const char *a = rows[i].name, *b = candidate;
      while (*a && *b && ((*a >= 'a' && *a <= 'z') ? *a - 32 : *a) == *b) {
        ++a;
        ++b;
      }
      if (!*a && !*b)
        return int(i);
    }
    return -1;
  }
};

struct Request {
  Action action = Action::None;
  char name[maxName + 1]{};
  unsigned generation = 0;
};

struct Editor {
  Mode mode = Mode::Closed;
  Notice notice = Notice::None;
  Name draft{};
  int selected = 0;
  int target = -1;
  unsigned stamp = 0;
  uint8_t pending = 0;
  bool okDown = false;

  bool active() const { return mode != Mode::Closed; }
  bool reviewing() const {
    return mode == Mode::Save || mode == Mode::Replace || mode == Mode::Boot;
  }
  int confirmKey() const {
    return mode == Mode::Save ? 64 : mode == Mode::Replace ? 65 : mode == Mode::Boot ? 66 : -1;
  }
  void enter(Mode next, Notice reason = Notice::None) {
    mode = next;
    notice = reason;
    pending = 0;
    okDown = false;
    if (next == Mode::Closed || next == Mode::Browse)
      draft = {};
    if (!reviewing())
      target = -1;
  }
  void toggle() { enter(active() ? Mode::Closed : Mode::Browse); }
  void invalidate(Notice reason) {
    if (active())
      enter(mode == Mode::Browse || mode == Mode::Boot ? Mode::Browse : Mode::Edit, reason);
  }
  void turn(int delta, const Directory &dir) {
    if (mode == Mode::Edit) {
      draft.move(delta);
      notice = Notice::None;
    } else if (mode == Mode::Browse && dir.present && dir.count) {
      selected += delta;
      if (selected < 0)
        selected = 0;
      if (unsigned(selected) >= dir.count)
        selected = int(dir.count) - 1;
      notice = Notice::None;
    }
  }
  static bool reserved(const char *name, unsigned n) {
    if (n == 3)
      return !strcmp(name, "CON") || !strcmp(name, "NUL") || !strcmp(name, "AUX") ||
             !strcmp(name, "PRN");
    return n == 4 && name[3] >= '1' && name[3] <= '9' &&
           (!strncmp(name, "COM", 3) || !strncmp(name, "LPT", 3));
  }
  void preview(const Directory &dir) {
    const auto n = strlen(draft.text);
    if (!n)
      notice = Notice::Empty;
    else if (draft.text[0] == ' ' || draft.text[n - 1] == ' ')
      notice = Notice::Spaces;
    else if (reserved(draft.text, unsigned(n)))
      notice = Notice::Reserved;
    else if (!dir.present)
      notice = Notice::Missing;
    else {
      target = dir.find(draft.text);
      if (target < 0 && dir.count >= capacity) {
        notice = Notice::Full;
        return;
      }
      stamp = dir.generation;
      enter(target < 0 ? Mode::Save : Mode::Replace);
      okDown = true;
    }
  }

  // The surface owner pairs edges and suppresses hardware repeats. A preview
  // cannot inherit a held confirmation key or a release from another page.
  void down(unsigned note, const Directory &dir) {
    if (!active())
      return;
    if (note == escape) {
      if (mode == Mode::Browse)
        enter(Mode::Closed);
      else if (mode == Mode::Edit || mode == Mode::Boot)
        enter(Mode::Browse);
      else
        enter(Mode::Edit);
    } else if (mode == Mode::Browse) {
      if (note == saveAs)
        enter(Mode::Edit);
      else if (!dir.present)
        notice = Notice::Missing;
      else if (note == useAtBoot && unsigned(selected) < dir.count) {
        target = selected;
        stamp = dir.generation;
        enter(Mode::Boot);
        okDown = true;
      } else if (note >= 16 && note < 32) {
        const unsigned slot = note >= 24 ? note - 24 : note - 8;
        if (slot < dir.count) {
          selected = int(slot);
          notice = Notice::None;
        }
      }
    } else if (mode == Mode::Edit && note < 40) {
      notice = Notice::None;
      if (note == del)
        draft.erase();
      else if (note == ok)
        preview(dir);
      else if (!draft.insert(layout[note]))
        notice = Notice::Long;
    } else if (!okDown && int(note) == confirmKey())
      pending = uint8_t(note);
  }
  Request up(unsigned note, bool cancelled, const Directory &dir) {
    if (okDown && note == (mode == Mode::Boot ? useAtBoot : ok)) {
      okDown = false;
      if (cancelled)
        enter(mode == Mode::Boot ? Mode::Browse : Mode::Edit);
    }
    if (!pending || note != pending)
      return {};
    pending = 0;
    if (cancelled || int(note) != confirmKey())
      return {};
    if (!dir.present || stamp != dir.generation) {
      invalidate(dir.present ? Notice::Changed : Notice::Missing);
      return {};
    }
    Request req;
    req.generation = stamp;
    req.action = mode == Mode::Save      ? Action::Save
                 : mode == Mode::Replace ? Action::Replace
                                         : Action::Boot;
    strcpy(req.name, target < 0 ? draft.text : dir.rows[target].name);
    return req;
  }
};
} // namespace apc::files
