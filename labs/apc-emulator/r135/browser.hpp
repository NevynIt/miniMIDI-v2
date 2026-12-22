#pragma once
#include "sound.hpp"
#include "r113/player_view.hpp"
#include <cstdio>

namespace r135 {
enum class PhaseUI : u8 {
  Browse,
  Reading,
  Waiting,
  Loading,
  Switching,
  Ready,
  Cancelled,
  Error
};
struct Level {
  Location at;
  char name[32]{};
  bool presets = false;
};
inline const char *type(Kind k) {
  return k == Kind::Folder ? "DIR" : k == Kind::DS ? "DS" : "SF2";
}
inline const char *reason(State s) {
  switch (s) {
  case State::Missing:
    return "FILE MISSING";
  case State::Unsupported:
    return "UNSUPPORTED";
  case State::BadData:
    return "BAD DATA";
  case State::TimedOut:
    return "TIMEOUT";
  case State::NoProgram:
    return "NO PROGRAM";
  case State::Full:
    return "LIMIT";
  case State::Changed:
    return "FILE CHANGED";
  case State::Failed:
    return "READ FAILED";
  case State::Empty:
    return "NO ZONES";
  case State::BadPath:
    return "BAD PATH";
  default:
    return "";
  }
}

// One foreground owner. folder/row is local to this surface. Reading and
// painting never access live Music objects beyond the explicitly shared port.
template <class Reader, class Engine = Sound> struct Browser {
  Engine &sound;
  Reader &reader;
  Page page{};
  Level path[depthLimit + 1]{};
  unsigned depth = 0, progress = 0, stale = 0, timeouts = 0, overflow = 0;
  bool shown = false, reading = false, follow = false;
  u32 sequence = 0, stamp = 0, generation = 0, now = 0, shifted = 0;
  int staging = -1;
  Query query{};
  Item wanted{}, labels[2]{};
  char sourceLabel[2][80]{};
  PhaseUI state = PhaseUI::Browse;
  State error = State::Pending;
  bool retryList = false;
  Browser(Engine &s, Reader &r) : sound(s), reader(r) { std::strcpy(path[0].name, "LIBRARY"); }
  Location &loc() { return path[depth].at; }
  const Item *focus() const { return page.at(path[depth].at.row); }
  const Item *current() const {
    unsigned i = sound.selected.load(std::memory_order_acquire);
    return i ? &labels[i - 1] : nullptr;
  }
  bool busy() const {
    return state == PhaseUI::Loading || state == PhaseUI::Switching ||
           state == PhaseUI::Waiting;
  }
  void stopRead() {
    if (reading)
      reader.cancel();
    reading = false;
    if (staging >= 0) {
      auto &slot = sound.slots[staging];
      if (slot.phase.load() == Phase::Filling)
        slot.phase.store(Phase::Free);
      staging = -1;
    }
  }
  void fail(State why, bool list = false) {
    stopRead();
    error = why;
    state = PhaseUI::Error;
    retryList = list;
  }
  void list(Op op = Op::List, Identity id = {}, int delta = 0) {
    stopRead();
    shifted = stamp = now;
    state = PhaseUI::Reading;
    error = State::Pending;
    query = {++sequence, op, loc(), id, delta};
    follow = op == Op::Find;
    page.count = page.first = page.total = 0;
    progress = 0;
    reader.begin(query, page, nullptr, now);
    reading = true;
  }
  void enter(const Item &item) {
    Item copy = item;
    if (copy.id.kind == Kind::Folder || copy.id.kind == Kind::SF2) {
      if (depth == depthLimit) {
        fail(State::Full);
        return;
      }
      auto &child = path[++depth];
      child.at = {copy.id.source, 0};
      child.presets = copy.id.kind == Kind::SF2;
      std::snprintf(child.name, sizeof child.name, "%.31s", copy.name);
      list();
    } else {
      stopRead();
      wanted = copy;
      progress = 0;
      error = State::Pending;
      state = PhaseUI::Waiting;
    }
  }
  void tryLoad() {
    for (unsigned i = 0; i < 2; ++i) {
      auto &slot = sound.slots[i];
      if (slot.phase.load(std::memory_order_acquire) != Phase::Free)
        continue;
      slot.phase.store(Phase::Filling);
      slot.generation = generation;
      staging = int(i);
      query = {++sequence, Op::Load, loc(), wanted.id};
      stamp = now;
      reader.begin(query, page, &slot.program, now);
      reading = true;
      state = PhaseUI::Loading;
      break;
    }
  }
  void move(int delta, bool pad = false) {
    if (!page.total)
      return;
    auto &pos = loc().row;
    auto next = pad ? int64_t(page.first) + delta
                    : std::clamp<int64_t>(int64_t(pos) + delta, 0, int64_t(page.total) - 1);
    if (next < 0 || next >= page.total)
      return;
    pos = u32(next);
    shifted = now;
    if (!page.at(pos)) {
      list();
      return;
    }
    if (query.op == Op::Load)
      stopRead();
    follow = false;
    error = State::Pending;
    state = PhaseUI::Browse;
  }
  void handle(Action a) {
    generation = a.generation;
    if (a.key == Key::Open) {
      shown = true;
      list();
      return;
    }
    if (a.key == Key::Close) {
      shown = false;
      stopRead();
      state = PhaseUI::Browse;
      return;
    }
    if (!shown)
      return;
    // A gesture before the next audio boundary invalidates a proposed
    // switch, including one delivered just before Cancel.
    if (busy()) {
      stopRead();
      state = PhaseUI::Cancelled;
    }
    switch (a.key) {
    case Key::Builtin:
    case Key::Panic:
    case Key::Cancel:
      follow = false;
      stopRead();
      error = State::Pending;
      state = a.key == Key::Builtin ? PhaseUI::Ready : PhaseUI::Cancelled;
      return;
    case Key::Back:
      if (depth)
        --depth;
      list();
      return;
    case Key::Page:
      move(a.value * int(pageSize));
      return;
    case Key::Move:
      move(a.value);
      return;
    case Key::Pick:
      move(a.value, true);
      return;
    case Key::Bank:
      if (path[depth].presets && focus())
        list(Op::Bank, focus()->id, a.value);
      return;
    case Key::Program:
      if (!path[depth].presets) {
        fail(State::NoProgram, true);
        return;
      }
      list(Op::Find, {loc().folder, 0, u16(a.value >> 7), u16(a.value & 127), Kind::Preset});
      return;
    case Key::Enter:
      if (state == PhaseUI::Error && retryList) {
        list();
        return;
      }
      if (auto *item = focus())
        enter(*item);
      else if (!reading)
        list();
      return;
    default:
      return;
    }
  }
  void poll(u32 us) {
    now = us;
    Action event{};
    for (unsigned n = 0; n < Mail::size && sound.mail.pop(event); ++n)
      handle(event);
    unsigned dropped = sound.mail.overflow.load();
    if (dropped != overflow) {
      overflow = dropped;
      fail(State::Full, true);
    }
    if (!shown)
      return;
    if (state == PhaseUI::Waiting)
      tryLoad();
    if (reading) {
      auto msg = reader.poll(now);
      bool loading = query.op == Op::Load;
      if (msg.generation != query.generation || msg.state == State::Pending) {
        if (msg.generation != query.generation)
          ++stale;
        if (now - stamp >= 1500000u) {
          ++timeouts;
          fail(State::TimedOut, !loading);
        }
      } else if (msg.state == State::More || msg.state == State::Done) {
        stamp = now;
        progress = std::min(msg.percent, 100u);
        if (!loading) {
          if (!page.valid(msg.row, msg.state == State::Done,
                          path[depth].presets ? loc().folder : 0)) {
            page.count = page.first = page.total = 0;
            fail(State::BadData, true);
            return;
          }
          if (state == PhaseUI::Reading)
            loc().row = msg.row;
          if (msg.state == State::Done) {
            reading = false;
            if (state == PhaseUI::Reading)
              state = PhaseUI::Browse;
            if (follow) {
              follow = false;
              const Item *pick = focus();
              if (!pick || pick->id.source != query.id.source ||
                  pick->id.bank != query.id.bank || pick->id.program != query.id.program)
                fail(State::NoProgram, true);
              else
                enter(*pick);
            }
          }
        } else if (msg.state == State::Done) {
          reading = false;
          auto &slot = sound.slots[staging];
          if (!slot.program.valid(wanted.id))
            fail(State::BadData);
          else {
            labels[staging] = wanted;
            // Keep a disambiguating parent with the audible identity.
            char dst[sizeof sourceLabel[0]]{};
            if (wanted.id.kind == Kind::Preset && depth > 1)
              std::snprintf(dst, sizeof dst, "%.20s / %.21s / %.31s", wanted.name,
                            path[depth].name, path[depth - 1].name);
            else
              std::snprintf(dst, sizeof dst, "%.43s / %.31s", wanted.name, path[depth].name);
            std::memcpy(sourceLabel[staging], dst, sizeof dst);
            state = PhaseUI::Switching;
            slot.phase.store(Phase::Offered, std::memory_order_release);
          }
        }
      } else
        fail(msg.state, !loading);
    }
    if (state == PhaseUI::Switching) {
      auto phase = sound.slots[staging].phase.load(std::memory_order_acquire);
      if (phase == Phase::Current && sound.selected.load() == unsigned(staging + 1)) {
        staging = -1;
        // An early pick can interrupt the progressive directory scan.
        // Refill that page once the sole reader is free again.
        if (page.count < std::min<u32>(pageSize, page.total - page.first))
          list();
        state = PhaseUI::Ready;
      } else if (phase == Phase::Free) {
        state = PhaseUI::Cancelled;
        staging = -1;
      }
    }
    unsigned lit = 63;
    if (auto *active = current())
      for (unsigned i = 0; i < page.count; i++)
        if (page.items[i].id == active->id)
          lit = i;
    u32 lights = page.count | ((loc().row - page.first) & 63) << 6 | (lit << 12) |
                 (u32(busy()) << 24) | (u32(path[depth].presets) << 25) |
                 (u32(page.first > 0) << 26) | (u32(page.total - page.first > pageSize) << 27) |
                 (u32(depth > 0) << 28);
    sound.mail.lamps.store(lights, std::memory_order_relaxed);
  }
  // 21 cells × eight rows. The frame is copied by R113, even during scrolling.
  static void caption(char *out, unsigned width, const char *s, unsigned tick) {
    unsigned n = unsigned(std::strlen(s));
    unsigned start =
        n <= width ? 0
                   : unsigned(std::clamp(int(tick % (n - width + 8)) - 4, 0, int(n - width)));
    unsigned i = 0;
    for (; i < width && i + start < n; ++i) {
      char c = s[i + start];
      if (c >= 'a' && c <= 'z')
        c -= 32;
      out[i] = c == '_' ? ' ' : c;
    }
    out[i] = 0;
  }
  const char *status() const {
    switch (state) {
    case PhaseUI::Reading:
      return "Scanning";
    case PhaseUI::Waiting:
      return "Waiting for tails";
    case PhaseUI::Switching:
      return "Switching";
    case PhaseUI::Loading:
      return "Loading";
    case PhaseUI::Ready:
      return "Ready";
    case PhaseUI::Cancelled:
      return "Cancelled";
    case PhaseUI::Error:
      return reason(error);
    default:
      return "Browse";
    }
  }
  void paint(r113::View &v) const {
    if (!shown || v.mode == r113::Mode::Panic)
      return;
    v.library = true;
    const auto &h = path[depth];
    auto &line = v.line;
    unsigned tick = (now - shifted) / 250000u;
    caption(line[0], 12, h.name, 0);
    unsigned n = unsigned(std::strlen(line[0]));
    if (page.total > 9999)
      std::snprintf(line[0] + n, 22 - n, " %u", unsigned(h.at.row + 1));
    else
      std::snprintf(line[0] + n, 22 - n, " %u/%u",
                    unsigned(page.total ? (h.at.row + 1) % 10000 : 0), unsigned(page.total));
    unsigned at = h.at.row - page.first;
    unsigned first = at > 0 && page.count > 3 ? std::min(at - 1, page.count - 3) : 0;
    for (unsigned r = 0; r < 3 && first + r < page.count; r++) {
      auto &it = page.items[first + r];
      bool here = at == first + r;
      if (here)
        v.inverse = u8(1u << (1 + r));
      auto row = line[1 + r];
      std::snprintf(row, 22, "%02u ", (first + r + 1) % 100);
      caption(row + 3, 18, it.name, here ? tick : 0);
    }
    if (auto *it = focus()) {
      if (it->id.kind == Kind::Preset)
        std::snprintf(line[4], 22, "SF2 B%03u P%03u", it->id.bank, it->id.program);
      else
        std::snprintf(line[4], 22, "%s  %s", type(it->id.kind),
                      it->id.kind == Kind::DS       ? "LOAD PRESET"
                      : it->id.kind == Kind::Folder ? "OPEN FOLDER"
                                                    : "OPEN BANK");
    }
    unsigned slot = sound.selected.load();
    if (state == PhaseUI::Loading)
      std::snprintf(line[5], 22, "LOAD %3u%%   CANCEL 7", progress);
    else if (state == PhaseUI::Error)
      std::snprintf(line[5], 22, "! %s RETRY", reason(error));
    else if (state == PhaseUI::Ready && slot) {
      auto &pr = sound.slots[slot - 1].program;
      std::snprintf(line[5], 22, "READY %u Z%s%s", pr.count, pr.shortened ? " TRIM" : "",
                    pr.reduced ? " LESS" : "");
    } else if (state == PhaseUI::Browse)
      std::strcpy(line[5], "K1 MOVE  RIGHT OPEN");
    else
      caption(line[5], 21, status(), 0);
    if (slot) {
      auto &it = labels[slot - 1];
      auto &pr = sound.slots[slot - 1].program;
      if (it.id.kind == Kind::Preset)
        std::snprintf(line[6], 22, "LIVE SF2%cB%uP%u", (pr.shortened || pr.reduced) ? '*' : ' ',
                      it.id.bank, it.id.program);
      else
        std::snprintf(line[6], 22, "LIVE DS%s%s", pr.shortened ? " TRIM" : "",
                      pr.reduced ? " LESS" : "");
      caption(line[7], 21, sourceLabel[slot - 1], now / 250000u);
    } else {
      std::strcpy(line[6], "LIVE BUILT IN");
      std::strcpy(line[7], "REED");
    }
  }
};
} // namespace r135
