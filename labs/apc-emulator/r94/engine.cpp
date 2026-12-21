#include "engine.hpp"
#include "../r68/picker.hpp"
#include "assets.hpp"
#include "instrument.hpp"
#include <cstring>

// Actual one-instance R90 owner, compiled from the pinned package.
extern "C" {
unsigned revision();
unsigned value(unsigned);
bool restore(unsigned, unsigned, unsigned, unsigned);
bool change(unsigned, unsigned, unsigned, unsigned);
bool turn(unsigned, unsigned, unsigned, unsigned);
}
namespace {
using namespace trio;
using apc::map::Input;
constexpr unsigned voice = 8, presets = 9;
enum Key : uint8_t { Up, Held, Latched };
struct Snapshot {
  unsigned session = 0, rev = 0, v[3]{};
};
struct Peer {
  unsigned session = 1, seq = 0, page = 0, focus = 0;
  bool online = true, sustain = false, paused = false;
  Key keys[128]{};
  Snapshot seen{}, delayed{};
};
struct Desk {
  Peer peer[Count];
  uint8_t owners[128]{}; // bit per source, one gate per pitch
  bool buttons[128]{}, pianoCommands[128]{};
  apc::map::Picker pick;
  unsigned conflicts = 0, stale = 0, retired = 0, duplicates = 0;
  uint32_t frames = 0;
};
Desk desk;
samples::Instrument &instrument() {
  // Construct after the native kernel table is ready.
  static samples::Instrument player;
  return player;
}
int16_t block[128];
Report report;
Snapshot current(const Peer &p) {
  return {p.session, revision(), {value(0), value(1), value(2)}};
}
unsigned receive(Peer &p, const Snapshot &frame) {
  if (!p.online || frame.session != p.session || frame.rev < p.seen.rev) {
    ++desk.stale;
    return OldFeedback;
  }
  p.seen = frame;
  return OK;
}
void publish() {
  for (auto &p : desk.peer)
    if (p.online && !p.paused)
      receive(p, current(p));
}
void applyCC() {
  for (unsigned i = 0; i < 3; ++i)
    instrument().midi(176, reed::cc[i], value(i));
}
unsigned result(unsigned prior, bool accepted) {
  if (!accepted)
    return Full;
  if (prior == revision())
    return NoChange;
  applyCC();
  publish();
  return Applied;
}
unsigned edit(Peer &p, unsigned base, unsigned k, unsigned v, bool preset) {
  if (k >= 3 || (!preset && v > 127))
    return Invalid;
  if (base != revision()) {
    // Reply with applied values. Never retry a stale absolute automatically.
    ++desk.conflicts;
    receive(p, current(p));
    return Conflict;
  }
  unsigned values[] = {value(0), value(1), value(2)};
  if (preset)
    memcpy(values, reed::presets[k], sizeof(values));
  else
    values[k] = v;
  return result(base, change(base, values[0], values[1], values[2]));
}
void lift(unsigned source, unsigned n) {
  auto &owners = desk.owners[n];
  if (owners & (1u << source)) {
    owners &= ~(1u << source);
    if (!owners)
      instrument().midi(128, n, 0);
  }
  desk.peer[source].keys[n] = Up;
}
void pedal(unsigned source, bool down) {
  auto &p = desk.peer[source];
  p.sustain = down;
  if (!down)
    for (unsigned n = 0; n < 128; ++n)
      if (p.keys[n] == Latched)
        lift(source, n);
}
void release(unsigned source) {
  auto &p = desk.peer[source];
  for (unsigned n = 0; n < 128; ++n)
    lift(source, n);
  p.sustain = false;
  if (source == Piano) {
    p.page = 0; // the left pedal is momentary
    memset(desk.pianoCommands, 0, sizeof(desk.pianoCommands));
  }
  if (source == APC) {
    desk.pick.input(Input::Reset, 0, desk.frames / 48);
    memset(desk.buttons, 0, sizeof(desk.buttons));
  }
}
void panic() {
  for (unsigned i = 0; i < Count; ++i)
    release(i);
  instrument().midi(176, 120, 0);
  applyCC();
}
unsigned keybed(unsigned source, unsigned st, unsigned n, unsigned v,
                unsigned base) {
  auto &p = desk.peer[source];
  if (st == 176) {
    if (source == Piano && n == 67) {
      p.page = (v >= 64);
      return OK;
    }
    if (n != 64)
      return Unbound;
    pedal(source, v >= 64);
    return OK;
  }
  if (st != 144 && st != 128)
    return Unbound;
  if (source == Piano && (n < 21 || n > 108))
    return Unbound;
  auto &key = p.keys[n];
  auto &command = desk.pianoCommands[n];
  if (st == 128 || !v) {
    // The press owns its release even if the left pedal changed mode.
    if (source == Piano && command)
      command = false;
    else if (key == Held) {
      if (p.sustain)
        key = Latched;
      else
        lift(source, n);
    }
    return OK;
  }
  if (key == Held || (source == Piano && command))
    return NoChange;
  if (source == Piano && p.page && (n < 48 || n > 71)) {
    // A held musical note may still be under the right pedal. Preserve it.
    command = true;
    if (n == 21 || n == 23) {
      p.focus = (n == 23);
      return OK;
    }
    if (n >= 24 && n <= 26 && !desk.pianoCommands[22])
      return edit(p, base, n - 24, 0, true);
    return Unbound; // Includes Store. Never write media or recall by mistake.
  }
  if (key == Latched)
    lift(source, n);
  key = Held;
  // A finite sample can end or be stolen while a pedal still owns its gate.
  // Coalesce only while the current attack is actually sounding.
  auto &player = instrument();
  bool sounding = false;
  if (desk.owners[n])
    for (auto &voice : player.voices)
      if (voice.z && voice.id == player.keys[n].id && !voice.released)
        sounding = true;
  if (!sounding)
    player.midi(144, n, v);
  desk.owners[n] |= 1u << source;
  return OK;
}
unsigned panel(unsigned st, unsigned n, unsigned v, unsigned base) {
  auto &p = desk.peer[APC];
  auto &pick = desk.pick;
  const auto ms = desk.frames / 48;
  if (st == 176) {
    if (pick.selecting || p.page || n < 48 || n > 50 || (v != 1 && v != 127))
      return Unbound;
    const auto prior = revision();
    p.focus = n - 48;
    return result(prior,
                  turn(1, st, n, v)); // relative, based on the latest state
  }
  if (st != 144 && st != 128)
    return Unbound;
  const bool down = st == 144 && v;
  if (desk.buttons[n] == down)
    return NoChange;
  desk.buttons[n] = down;
  if (n == 98 || n == 86) {
    pick.input(n == 98 ? Input::Shift : Input::Select, down, ms);
    return OK;
  }
  if (n == 81 && down && pick.modified()) {
    panic();
    return OK;
  }
  if (pick.selecting) {
    if (n != 24 && n != 25)
      return Unbound;
    const unsigned f = pick.input(down ? Input::PadDown : Input::PadUp, n, ms);
    if (f & apc::map::Chosen)
      p.page = pick.page == presets;
    return OK;
  }
  if (!down)
    return OK;
  if (n >= 64 && n < 67) {
    p.focus = n - 64;
    return OK;
  }
  if (p.page && n >= 32 && n <= 34)
    return edit(p, base, n - 32, 0, true);
  if (!p.page && n >= 16 && n < 40) {
    p.focus = 4 - n / 8;
    return edit(p, base, p.focus, ((n % 8) * 127 + 3) / 7, false);
  }
  return Unbound;
}
unsigned sum(const uint8_t *p) {
  unsigned n = 0;
  for (unsigned i = 0; i < 128; ++i)
    n += p[i] != 0;
  return n;
}
} // namespace

unsigned startReed() {
  desk = Desk{};
  desk.pick.page = voice;
  auto &ins = instrument();
  if (!ins.load(reed::catalog, sizeof(reed::catalog)) ||
      ins.index.head->files != 1 || ins.index.head->programs != 1 ||
      ins.index.files[0].size != sizeof(reed::sound) ||
      ~samples::update(~0u, reed::sound, sizeof(reed::sound)) !=
          ins.index.files[0].crc)
    return 0;
  ins.limit = 6;
  ins.streamKBps = 800;
  ins.wet = true;
  for (auto &fx : ins.fx)
    fx.reset();
  const auto *v = reed::presets[1];
  if (!restore(1, v[0], v[1], v[2]))
    return 0;
  applyCC();
  publish();
  return 1;
}

unsigned perform(unsigned source, unsigned session, unsigned sequence,
                 unsigned op, unsigned a, unsigned b, unsigned c,
                 unsigned base) {
  if (source >= Count || op > Panic)
    return Invalid;
  auto &p = desk.peer[source];
  if (session != p.session) {
    ++desk.retired;
    return OldSession;
  }
  if (!p.online && op != Connect)
    return Offline;
  if (sequence <= p.seq) {
    ++desk.duplicates;
    return Duplicate;
  }
  p.seq = sequence;
  switch (op) {
  case Connect:
    if (a > 1)
      return Invalid;
    if (bool(a) == p.online)
      return NoChange;
    if (!a) {
      p.delayed = p.seen;
      release(source);
      p.online = false;
    } else {
      ++p.session;
      p.seq = 0;
      p.online = true;
      p.paused = false;
      receive(p, current(p));
    }
    return OK;
  case HoldFeedback:
    if (!p.paused && a)
      p.delayed = p.seen;
    p.paused = bool(a);
    if (!p.paused)
      return receive(p, current(p));
    return OK;
  case LateFeedback:
    if (!p.delayed.rev)
      return Unbound;
    return receive(p, p.delayed);
  case Keybed:
  case Panel:
    if (a > 255 || b > 127 || c > 127)
      return Invalid;
    if (op == Panel)
      return source == APC ? panel(a, b, c, base) : Invalid;
    return keybed(source, a, b, c, base);
  case Set:
  case Preset:
    if (source != Browser)
      return Invalid;
    return edit(p, base, a, b, op == Preset);
  case Navigate:
    if (source != Browser || a > 1)
      return Invalid;
    p.page = a;
    return OK;
  case Focus:
    if (source != Browser || a > 2)
      return Invalid;
    p.focus = a;
    return OK;
  case Release:
    release(source);
    return OK;
  case Panic:
    panic();
    return OK;
  }
  return Invalid;
}

const int16_t *renderReed() {
  auto &p = instrument();
  for (unsigned i = 0; p.request(); ++i) {
    auto q = p.cache.request;
    if (i >= 64 || q.file || q.offset > sizeof(reed::sound) ||
        q.size > sizeof(reed::sound) - q.offset ||
        !p.cache.supply(reed::sound + q.offset, q.size))
      return nullptr;
  }
  p.tick();
  for (unsigned i = 0; i < 64; i++) {
    block[2 * i] = p.left[i];
    block[2 * i + 1] = p.right[i];
  }
  desk.frames += 64;
  desk.pick.input(Input::Tick, 0, desk.frames / 48);
  return block;
}

const Report *readback() {
  auto &d = desk;
  auto &ins = instrument();
  auto &s = ins.stats;
  report = {{revision(), value(0),     value(1),      value(2),
             d.frames,   ins.active(), sum(d.owners), d.owners[71],
             s.attacks,  s.releases,   s.steals,      s.starved,
             s.missing,  s.dropped,    s.clipped,     d.conflicts,
             d.stale,    d.retired,    d.duplicates,  s.peakVoices},
            {}};
  for (unsigned i = 0; i < Count; i++) {
    auto &p = d.peer[i];
    unsigned held = 0, ring = 0, commands = 0, buttons = 0;
    for (auto key : p.keys) {
      held += key == Held;
      ring += key == Latched;
    }
    if (i == Piano)
      for (auto key : d.pianoCommands)
        commands += key;
    if (i == APC)
      for (auto key : d.buttons)
        buttons += key;
    const uint32_t row[words] = {p.seen.rev,
                                 p.seen.v[0],
                                 p.seen.v[1],
                                 p.seen.v[2],
                                 p.session,
                                 p.seq,
                                 p.online,
                                 p.page,
                                 p.focus,
                                 p.sustain,
                                 held,
                                 ring,
                                 commands,
                                 p.paused,
                                 p.keys[71],
                                 i == APC && desk.pick.selecting,
                                 buttons,
                                 p.delayed.rev,
                                 p.delayed.session,
                                 i == APC ? unsigned(desk.pick.candidate + 1)
                                          : 0u};
    memcpy(report.peer[i], row, sizeof(row));
  }
  return &report;
}

unsigned led(unsigned n) {
  auto &p = desk.peer[APC];
  if (!p.online)
    return 0;
  if (n >= 40 && (n < 64 || n > 66))
    return 0;
  if (n >= 40)
    return 0x9000u | unsigned(!desk.pick.selecting && n == 64 + p.focus);
  if (desk.pick.selecting) {
    if (n != 24 && n != 25)
      return 0x9600;
    return 0x9600 |
           (unsigned(desk.pick.candidate) == unsigned(apc::map::indexOf(n))
                ? 3
                : (n == 24 + p.page ? 28 : 36));
  }
  if (p.page) {
    if (n < 32 || n > 34)
      return 0x9600;
    auto match = !memcmp(p.seen.v, reed::presets[n - 32], sizeof(p.seen.v));
    return match ? 0x961c : 0x9624;
  }
  if (n < 16)
    return 0x9600;
  const unsigned k = 4 - n / 8;
  const unsigned bin = (7 * p.seen.v[k] + 63) / 127;
  const unsigned color[] = {8, 36, 28};
  return n % 8 == bin ? 0x9603 : (n % 8 < bin ? 0x9600 : 0x9000) | color[k];
}
