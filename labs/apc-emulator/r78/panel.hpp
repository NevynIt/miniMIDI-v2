#pragma once
#include "../r66/oled.hpp"
#include "../r68/picker.hpp"
#include "band.hpp"

namespace set78 {
namespace f = apc::files;
namespace map = apc::map;
using map::Input;
enum Page : unsigned { Patterns = 3, Mixer = 4, Drums = 6, Files = 7, Voice = 8 };
constexpr const char *names[] = {"", "", "", "Patterns", "Mixer", "", "Drums", "Files", "Voice", ""};
constexpr const char *levels[] = {"Lower", "Upper", "Pads", "Band", "Main"};
constexpr int gains[] = {0, 15, 30, 45, 60, 75, 90, 100};
constexpr unsigned pcs[] = {0, 1, 3};

struct Panel {
  Band band;
  map::Picker picker;
  f::Editor editor;
  f::Directory dir;
  char message[96] = "Pocket ready";
  bool held[128]{}, previewLoad = false, loadArmed = false, loadDown = false;
  unsigned generation = 0, commits = 0, recalls = 0, hits = 0, lastVelocity = 0, lastVoice = 0;
  bool pendingPad[40]{};
  unsigned page() const { return picker.page; }
  template <class... A> void say(const char *fmt, A... args) {
    if constexpr (sizeof...(args))
      std::snprintf(message, sizeof message, fmt, args...);
    else
      std::snprintf(message, sizeof message, "%s", fmt);
  }
  void sync() {
    dir = {};
    dir.count = session.count;
    dir.generation = ++generation;
    dir.present = session.mounted;
    for (unsigned i = 0; i < dir.count; ++i) {
      auto &d = dir.rows[i];
      auto &s = session.entries[i];
      strcpy(d.name, s.name);
      d.revision = s.generation;
      if (!strcmp(d.name, session.boot.name)) dir.boot = int(i);
    }
    editor.selected = std::max(0, dir.find(session.source.name));
  }
  void cancel() {
    r65::cancel();
    previewLoad = loadArmed = loadDown = false;
    editor.pending = 0;
  }
  void resetEditor() {
    cancel();
    editor = {};
    sync();
    if (page() == Files) editor.toggle();
  }
  void gesture(Input action, int v, unsigned ms) {
    auto r = picker.input(action, v, ms);
    if (r & map::PedalDown) band.sustain(true);
    if (r & map::PedalUp) band.sustain(false);
    if (r & map::Opened) {
      cancel();
      if (editor.reviewing())
        editor.enter(editor.mode == f::Mode::Boot ? f::Mode::Browse : f::Mode::Edit);
      say("Choose a blue pad");
    }
    if (r & map::Chosen) {
      resetEditor();
      say("%s", names[page()]);
    }
    if (r & map::Cancelled) say("Back to %s", names[page()]);
  }
  void next() {
    unsigned i = page();
    do
      i = (i + 1) % map::pages;
    while (!*names[i]);
    picker.go(i);
    resetEditor();
    say("%s", names[i]);
  }
  bool update(const Tone &t) {
    if (previewLoad || editor.reviewing()) {
      say("Finish or cancel Files first");
      return false;
    }
    if (!band.apply(t)) {
      say("Finish recording first");
      return false;
    }
    if (r65::edit(t) != Result::Ok) return false;
    session.dirty |= band.takeRows() != t.count;
    return true;
  }
  bool idle() {
    if (band.song.transport().playing || band.song.transport().paused || band.armed()) {
      say("Press Stop first");
      return false;
    }
    return true;
  }
  void confirmLoad() {
    if (!idle()) return;
    if (band.live()) {
      say("Release keys and sustain first");
      return;
    }
    const char *name = dir.rows[editor.selected].name;
    if (r65::load(name, true) != Result::Ok) {
      say("Invalid folder. Kept edits");
      cancel();
      return;
    }
    if (!band.load()) {
      say("Invalid sample pack");
      return;
    }
    ++recalls;
    resetEditor();
    say("Loaded %s / v%u", session.source.name, session.source.generation);
  }
  void file(unsigned n, bool down, bool cancelled = false) {
    if (previewLoad) {
      if (n == f::escape && down) {
        cancel();
        say("Load cancelled");
      } else if (n == 33 && !down) {
        if (cancelled)
          cancel();
        else
          loadArmed = true;
      } else if (n == 67 && loadArmed) {
        if (!down && loadDown && !cancelled) confirmLoad();
        loadDown = down;
      }
      return;
    }
    if (down) {
      if (editor.mode == f::Mode::Browse && n == 33 && dir.count && idle()) {
        previewLoad = true;
        say(session.dirty ? "Discard edits? Track 4 loads" : "Track 4 loads");
        return;
      }
      if (n == f::escape) {
        cancel();
        say("Cancelled");
      }
      if (n == f::ok && editor.mode == f::Mode::Edit) {
        if (!idle()) return;
        if (!band.capture()) {
          say("Take too long. Maximum 56 events");
          return;
        }
      }
      auto before = editor.mode;
      editor.down(n, dir);
      if (!editor.active()) {
        gesture(Input::Back, 0, 0);
        return;
      }
      if (before == f::Mode::Edit && editor.reviewing()) {
        auto check = r65::preview(editor.draft.text);
        if (check != (editor.mode == f::Mode::Save ? Result::New : Result::Replace)) {
          editor.invalidate(f::Notice::Changed);
          say("Review the name again");
          return;
        }
        say(editor.mode == f::Mode::Save ? "Track 1 saves" : "Track 2 replaces");
      }
      if (editor.mode == f::Mode::Edit)
        say("Name / %s", editor.draft.text);
      else if (editor.mode == f::Mode::Browse && dir.count)
        say("Selected %s", dir.rows[editor.selected].name);
      else if (editor.mode == f::Mode::Boot)
        say("Track 3 sets boot");
      return;
    }
    auto req = editor.up(n, cancelled, dir);
    if (cancelled && !editor.reviewing()) r65::cancel();
    if (req.action == f::Action::None) return;
    if (!idle()) {
      cancel();
      editor.invalidate(f::Notice::Changed);
      return;
    }
    bool boot = req.action == f::Action::Boot, replace = req.action == f::Action::Replace;
    auto result = boot ? r65::choose_boot(req.name) : r65::confirm(replace);
    if (result != Result::Ok) {
      editor.invalidate(f::Notice::Failed);
      say("Write failed. Edits retained");
      return;
    }
    ++commits;
    sync();
    editor.selected = dir.find(req.name);
    editor.enter(f::Mode::Browse, boot      ? f::Notice::Marked
                                  : replace ? f::Notice::Replaced
                                            : f::Notice::Saved);
    say(boot ? "Boot / %s" : "Saved %s / v%u", req.name, session.source.generation);
  }
  void knob(unsigned k, int d) {
    if (!d || picker.selecting || k > 7) return;
    if (page() == Files && !k) {
      if (!previewLoad) editor.turn(d, dir);
      return;
    }
    Tone t = session.edit;
    if (k == 0)
      t.split = uint8_t(std::clamp(t.split + d, 48, 72));
    else if (k <= 4)
      t.gain[k - 1] = uint8_t(std::clamp(t.gain[k - 1] + d, 0, 100));
    else if (k == 5)
      t.kit = uint8_t(std::clamp(t.kit + d, 0, 7));
    else if (k == 6)
      t.ember = d > 0;
    else
      t.level = uint8_t(std::clamp(t.level + d, 0, 100));
    if (update(t)) {
      if (!k)
        say("Split at MIDI %u", t.split);
      else if (k == 5)
        say("Kit / %s", kits[t.kit]);
      else if (k == 6)
        say(t.ember ? "Ember on" : "Dry");
      else
        say("%s / %u%%", levels[k == 7 ? 4 : k - 1], k == 7 ? t.level : t.gain[k - 1]);
    }
  }
  void pattern(int which) {
    if (band.scene(which))
      say(which < 0 ? "Cancelled" : which ? "Break next bar" : "Halo next bar");
    else
      say("Press Play first");
  }
  void pad(unsigned n) {
    unsigned i = map::indexOf(n);
    auto t = session.edit;
    if (page() == Drums) {
      if (i < 8) {
        t.kit = i;
        if (update(t)) say("%s / %u%% speed", kits[i], rates[i]);
      } else {
        auto h = map::strike(i);
        band.strike(h.voice, h.velocity);
        ++hits;
        lastVelocity = h.velocity;
        lastVoice = h.voice;
        say("%s / %u", drums[h.voice], h.velocity);
      }
    } else if (page() == Voice) {
      if (i < 6) {
        (i < 3 ? t.low : t.high) = pcs[i % 3];
        if (update(t)) say("%s / %s", i < 3 ? "Lower" : "Upper", voices[pcs[i % 3]]);
      } else if (i < 8)
        knob(6, i == 6 ? 1 : -1);
      else if (i <= 32)
        knob(0, int(48 + i - 8) - t.split);
    } else if (page() == Mixer) {
      unsigned row = i / 8;
      (row == 4 ? t.level : t.gain[row]) = gains[i % 8];
      if (update(t)) say("%s / %d%%", levels[row], gains[i % 8]);
    } else if (page() == Patterns) {
      if (n <= 2) pattern(n == 2 ? -1 : int(n));
      if (n == 32 || n == 33) {
        t.first = n - 32;
        if (update(t)) say(t.first ? "First note" : "Start on Play");
      }
      if (n == 39 && idle()) {
        band.song.clear({night::target, 0});
        band.deck.send(176, 64, 0, 2);
        band.deck.send(176, 120, 0, 2);
        band.deck.send(185, 120, 0, 2);
        band.capture();
        say("Track 4 cleared in RAM");
      }
    }
  }
  void transport(unsigned n) {
    if (n == 81) {
      bool hard = picker.modified();
      band.stop(hard);
      if (hard) {
        gesture(Input::Reset, 0, 0);
        resetEditor();
      }
      say(hard ? "Panic / Shift + Play resumes" : "Stopped");
    } else if (n == 91 && picker.modified()) {
      band.owner->resumeInput();
      say("Ready");
    } else if (band.owner->read().panic)
      say("Shift + Play resumes");
    else if (editor.reviewing() || previewLoad)
      say("Cancel or confirm first");
    else if (n == 91) {
      band.play();
      say(band.song.transport().playing ? "Playing" : "Paused");
    } else if (picker.modified()) {
      auto t = session.edit;
      t.first = !t.first;
      if (update(t)) say(t.first ? "First note" : "Start on Play");
    } else {
      band.seal();
      if (!band.owner->record(night::target))
        say("Track 4 busy");
      else
        say(band.recording() ? "Recording T4" : band.armed() ? "Armed T4" : "Take closed");
    }
  }
  void abort(unsigned n) {
    if (n >= 128 || !held[n]) return;
    held[n] = false;
    if (n < 40 && pendingPad[n]) {
      pendingPad[n] = false;
      gesture(Input::AbortPad, n, 0);
    } else if (page() == Files && !picker.selecting)
      file(n, false, true);
  }
  void blur() {
    memset(held, 0, sizeof held);
    memset(pendingPad, 0, sizeof pendingPad);
    gesture(Input::Reset, 0, 0);
    band.release();
    resetEditor();
    if (band.recording() || band.armed()) band.stop();
    say("Inputs released");
  }
  void input(unsigned port, unsigned status, unsigned n, unsigned v, unsigned ms) {
    if (port > 1 || n >= 128 || v >= 128 || (status != 176 && status != 144 && status != 128) ||
        band.broken)
      return;
    const bool down = status == 144 && v;
    if (!port) {
      if (band.owner->read().panic) return;
      if (status == 176) {
        if (n == 64) gesture(Input::Pedal, v >= 64, ms);
      } else {
        gesture(Input::Musical, 0, ms);
        auto prev = band.fallback;
        band.key(n, down ? v : 0);
        if (down)
          say(prev == band.fallback ? "Key %u / %s" : "Key %u / Soft outside Halo", n,
              voices[band.deck.selection]);
      }
      return;
    }
    if (status == 176) {
      if (n >= 48 && n <= 55 && v != 64) knob(n - 48, v < 64 ? int(v) : int(v) - 128);
      return;
    }
    if (held[n] == down) return;
    held[n] = down;
    if (n == 98 || n == 86) {
      gesture(n == 98 ? Input::Shift : Input::Select, down, ms);
      return;
    }
    if (!down) {
      if (n < 40 && pendingPad[n]) {
        pendingPad[n] = false;
        gesture(Input::PadUp, n, ms);
      } else if (page() == Files && !picker.selecting)
        file(n, false);
      return;
    }
    if (n == 81 || n == 91 || n == 93) {
      transport(n);
      return;
    }
    if (picker.modified() && n == 66) {
      gesture(Input::Back, 0, ms);
      return;
    }
    if (picker.selecting) {
      if (n < 40 && map::indexOf(n) < 10 && *names[map::indexOf(n)]) {
        pendingPad[n] = true;
        gesture(Input::PadDown, n, ms);
      }
      return;
    }
    if (picker.modified() && n == 67) {
      next();
      return;
    }
    if (page() == Files) {
      file(n, true);
      return;
    }
    if (band.owner->read().panic) return;
    if (n < 40) pad(n);
  }
};
} // namespace set78
