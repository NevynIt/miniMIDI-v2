#pragma once
#include "../r66/ram.hpp"
#include "../r68/picker.hpp"

// R85 silent surface comparison. A and B keep R68's Device encoder bank.
// F deliberately substitutes R66's direct Files chord on that same control.
namespace apc::bench {
using namespace apc::map;
using files::Mode;
#include "banks.inc"
enum Route { Sustain, Select, Direct };
enum Owner : uint8_t { Free, Panel, Chooser, File };
constexpr unsigned lampCount = 55;
constexpr unsigned noteAt(unsigned i) {
  return i < 40 ? i : i < 48 ? i + 24 : i < 53 ? i + 34 : i == 53 ? 91 : 93;
}
struct Surface {
  Picker pick{};
  files::RamCatalog ram{};
  Route route = Select;
  Owner held[128]{};
  bool keys[128]{}, pedal = false;
  unsigned panelDown = 0, keyCount = 0, attacks = 0, releases = 0, pedals = 0,
           lifts = 0;
  unsigned launches = 0, hits = 0, bleed = 0, blocks = 0, device = 0, main = 88;
  uint32_t now = 0;
  void enterPage() {
    ram.editor.enter(pick.page == 7 ? Mode::Browse : Mode::Closed);
  }
  void start(unsigned strategy, unsigned page, bool probes) {
    *this = Surface{};
    route = Route(strategy);
    pick.cross = route == Sustain;
    pick.probes = probes;
    pick.page = page;
    if (page == pick.previous)
      pick.previous = startPage;
    enterPage();
  }
  void gesture(Input input, int v = 0) {
    const unsigned f = pick.input(input, v, now);
    if (f & PedalDown) {
      pedal = true;
      ++pedals;
    }
    if (f & PedalUp) {
      pedal = false;
      ++lifts;
    }
    if (f & AlreadyDown)
      ++blocks;
    if (f & (Opened | Cancelled | Chosen)) {
      // Cancel pending confirmations on an overlay or page transition.
      // Keep down ownership until release, even if the same pad reappears.
      for (unsigned n = 0; n < 128; ++n) {
        if (held[n] == File)
          ram.editor.up(n, true, ram.dir);
        if (held[n] == Chooser || held[n] == File)
          held[n] = Panel;
      }
    }
    if (f & Chosen)
      enterPage();
  }
  void panic() {
    gesture(Input::Reset);
    for (unsigned i = 0; i < 128; ++i) {
      if (keys[i]) {
        keys[i] = false;
        ++releases;
      }
      held[i] = Free;
    }
    panelDown = keyCount = 0;
    enterPage();
  }
  void event(uint32_t ms, unsigned cable, unsigned status, unsigned n,
             unsigned v) {
    now = ms;
    gesture(Input::Tick);
    if (cable > 1 || n > 127 || v > 127)
      return;
    if (status == 176) {
      if (!cable && n == 64)
        gesture(Input::Pedal, v >= 64);
      if (cable && v != 64 && v) {
        const int step = v < 64 ? int(v) : int(v) - 128;
        if (n == 48 && !pick.selecting)
          ram.editor.turn(step, ram.dir);
        if (n == 55) {
          const int level = int(main) + step;
          main = level < 0 ? 0u : level > 127 ? 127u : unsigned(level);
        }
      }
      return;
    }
    if (status != 144 && status != 128)
      return;
    const bool down = status == 144 && v;
    if (!cable) {
      gesture(Input::Musical);
      if (keys[n] == down)
        return;
      keys[n] = down;
      if (down) {
        ++keyCount;
        ++attacks;
      } else {
        --keyCount;
        ++releases;
      }
      return;
    }
    const auto owner = held[n];
    if (down == (owner != Free))
      return;
    if (down) {
      held[n] = Panel;
      ++panelDown;
    } else {
      held[n] = Free;
      --panelDown;
    }
    if (n == 98 || n == 86)
      return gesture(n == 98 ? Input::Shift : Input::Select, down);
    if (!down) {
      if (owner == Chooser)
        gesture(Input::PadUp, n);
      if (owner == File)
        ram.apply(ram.editor.up(n, false, ram.dir), 125, int(main));
      return;
    }
    if (!pick.cross)
      gesture(Input::Musical);
    if (n == 81 && pick.modified())
      return panic();
    if (pick.selecting) {
      if (n < 40) {
        held[n] = Chooser;
        gesture(Input::PadDown, n);
      }
      if (n == 66 && pick.modified())
        gesture(Input::Back);
      return;
    }
    if (pick.modified()) {
      if (n == 66)
        return gesture(Input::Back);
      if (n == 67)
        return gesture(Input::Next);
      if (files::shortcut(true, n)) {
        if (route != Direct) {
          ++device;
          return;
        }
        if (pick.page == 7)
          return gesture(Input::Back);
        const auto result = pick.go(7);
        if (result == Chosen)
          enterPage();
        return;
      }
    }
    if (ram.editor.active()) {
      held[n] = File;
      ram.editor.down(n, ram.dir);
      if (!ram.editor.active())
        gesture(Input::Back);
      return;
    }
    // Count actions at the page dispatch boundary. No sequencer or synth
    // runs in this comparison. R66 uses the R31 Track 8 scene action.
    if (pick.page == 3 &&
        ((n >= 8 && n < 40) || (route == Direct && n >= 64 && n < 72)))
      ++launches;
    else if (pick.page == 6 && n < 32)
      ++hits;
    else if (n < 40 || (n >= 64 && n < 72))
      ++bleed;
  }
  const char *name() const {
    auto &e = ram.editor;
    int row = e.target >= 0 ? e.target : e.selected;
    return (e.mode == Mode::Browse || e.mode == Mode::Replace ||
            e.mode == Mode::Boot) &&
                   unsigned(row) < ram.dir.count
               ? ram.dir.rows[row].name
               : e.draft.text;
  }
  uint16_t lamp(unsigned i) const {
    const unsigned n = noteAt(i);
    const auto &e = ram.editor;
    if (n >= 40) {
      if (pick.selecting)
        return 0x9000;
      if (n == 86)
        return 0x9001;
      if (n >= 72)
        return 0x9000;
      return 0x9000 | unsigned(e.active() ? e.confirmKey() == int(n)
                                          : n == (pick.modified() ? 71u : 64u));
    }
    const unsigned k = indexOf(n);
    if (pick.selecting) {
      const bool test = k >= pages, on = k < pick.count(),
                 preview = pick.candidate == int(k);
      const unsigned color = preview          ? (on ? 3 : 8)
                             : k == pick.page ? 28
                             : !on            ? 0
                             : test           ? 48
                                              : 36;
      return (test && !preview && k != pick.page ? 0x9200 : 0x9600) | color;
    }
    if (e.active()) {
      if (n == files::escape)
        return 0x9604;
      if (e.mode == Mode::Edit) {
        const char ch = files::layout[n];
        return 0x9600 | (n == files::del          ? 8
                         : n == files::ok         ? 28
                         : ch == ' '              ? 3
                         : ch >= '0' && ch <= '9' ? 12
                                                  : 40);
      }
      if (e.mode == Mode::Browse) {
        if (n == 32)
          return 0x961c;
        if (n == 39)
          return 0x960c;
        const unsigned row = n >= 24 ? n - 24 : n - 8;
        if (n >= 16 && n < 32 && row < ram.dir.count)
          return row == unsigned(e.selected) ? 0x9628 : 0x9224;
      }
      return 0x9600;
    }
    if (pick.page >= pages)
      return k == pick.page ? 0x961c : 0x9600;
    return banks[pick.page][n];
  }
};
} // namespace apc::bench
