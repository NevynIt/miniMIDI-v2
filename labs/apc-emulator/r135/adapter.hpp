#pragma once
#include <atomic>
#include <cstdint>
#include <cstring>

namespace r135 {
using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;

// All names are display hints. Source is a stable non-zero token for an
// exact relative path, interned by the provider for the current medium.
// Distinct paths MUST have distinct tokens. Root is zero. No path hashes.
enum class Kind : u8 { Folder, SF2, DS, Preset };
struct Identity {
  u32 source = 0;
  u16 ordinal = 0, bank = 0, program = 0;
  Kind kind = Kind::Folder;
  bool operator==(const Identity &) const = default;
};
struct Item {
  Identity id;
  char name[72]{};
};
constexpr unsigned pageSize = 32, depthLimit = 12;
struct Location {
  u32 folder = 0, row = 0;
};
struct Page {
  u32 first = 0, total = 0;
  unsigned count = 0;
  Item items[pageSize]{};
  const Item *at(u32 row) const {
    return row >= first && row - first < count && row - first < pageSize ? &items[row - first]
                                                                         : nullptr;
  }
  bool valid(u32 row, bool complete, u32 sf2) const {
    if (count > pageSize || first > total || count > total - first ||
        (total && (row >= total || (complete && !at(row)))) || (!total && row))
      return false;
    for (unsigned i = 0; i < count; ++i) {
      const auto &it = items[i];
      if (!it.id.source || unsigned(it.id.kind) > unsigned(Kind::Preset) ||
          !std::memchr(it.name, 0, sizeof it.name))
        return false;
      if (sf2 ? (it.id.kind != Kind::Preset || it.id.source != sf2 ||
                 it.id.ordinal != first + i)
              : it.id.kind == Kind::Preset)
        return false;
    }
    return true;
  }
};

// R136 reader contract. One producer on the foreground owner. No callbacks
// from USB into the renderer. A cancelled operation must stop writing before
// its destination can be reused. Completion notices may arrive out of order.
enum class Op : u8 { List, Find, Bank, Load };
enum class State : u8 {
  Pending,
  More,
  Done,
  Missing,
  Unsupported,
  BadData,
  TimedOut,
  NoProgram,
  Full,
  Changed,
  Failed,
  Empty,
  BadPath
};
struct Query {
  u32 generation;
  Op op;
  Location at;
  Identity id; // Load or Find. Bank uses the signed delta below.
  int delta = 0;
};
struct Notice {
  u32 generation;
  State state;
  unsigned percent = 0;
  u32 row = 0; // actual cursor after List, Bank or Find
};
constexpr unsigned maxZones = 8;
#ifndef R135_FRAMES
#define R135_FRAMES 26460
#endif
constexpr unsigned capacity = R135_FRAMES;
static_assert(capacity <= 32768);
struct Zone {
  u16 offset, frames;
  u8 lo, hi, low, high, root;
  int8_t semitones;
  u16 gain, releaseMs;
  u32 rate;
};
struct Program {
  Identity id{};
  unsigned count = 0, used = 0;
  bool shortened = false, reduced = false;
  Zone zone[maxZones]{};
  // Target-owned PCM16, not on the stack. No outstanding read may refer
  // to it once the reader hands the slot over to the audio owner.
  int16_t pcm[capacity];
  bool valid(const Identity &expected) const {
    if (!(id == expected) || !count || count > maxZones || used > capacity)
      return false;
    for (unsigned i = 0; i < count; ++i) {
      auto z = zone[i];
      if (!z.frames || unsigned(z.offset) + z.frames > used || z.lo > z.hi || z.hi > 127 ||
          z.low > z.high || z.high > 127 || z.root > 127 || z.rate < 1000 || z.rate > 96000 ||
          z.gain > 16384 || z.releaseMs > 2000 || z.semitones < -48 || z.semitones > 48)
        return false;
    }
    return true;
  }
};

// Implement begin(Query,Page&,Program*,u32 now_us), poll(u32 now_us)->Notice
// and cancel(). List/Bank/Find fill Page in stable order, publish partial
// pages via More and finish with Done. One accepted row is already usable.
// Only a Load receives a Program. A read may span many foreground polls.
enum class Key : u8 {
  Open,
  Close,
  Move,
  Page,
  Bank,
  Pick,
  Enter,
  Back,
  Builtin,
  Cancel,
  Program,
  Panic
};
struct Action {
  u32 generation;
  Key key;
  int value;
};
struct Mail {
  // One writer per direction. The music owner allocates generations and
  // alone decides whether a completed load can become audible.
  static constexpr unsigned size = 32;
  std::atomic<u32> generation{}, written{}, read{}, overflow{}, lamps{};
  Action actions[size]{};
  void post(Key k, int v = 0) {
    u32 g = ++generation;
    u32 w = written.load(std::memory_order_relaxed);
    if (w - read.load(std::memory_order_acquire) == size) {
      ++overflow;
      return;
    }
    actions[w % size] = {g, k, v};
    written.store(w + 1, std::memory_order_release);
  }
  bool pop(Action &a) {
    u32 r = read.load(std::memory_order_relaxed);
    if (r == written.load(std::memory_order_acquire))
      return false;
    a = actions[r % size];
    read.store(r + 1, std::memory_order_release);
    return true;
  }
};
} // namespace r135
