#pragma once
#include "mini/memory.hpp"
#include "patchbay/engine.hpp"

// One 120 BPM rehearsal. All offsets are 48 kHz frames. The owner supplies a
// merged Memory destination and takes a snapshot between rendering windows.
namespace r125 {
constexpr unsigned barFrames = 96000, length = 8 * barFrames;
constexpr mini::Tick ticks = mini::bar / barFrames;
static_assert(ticks * barFrames == mini::bar);
enum Lane : uint8_t { Played, Grid, Delta };
using Memory = mini::Memory<64>;
using Phrase = mini::Phrase<64>;

// Bind actual Patchbay IDs once. Memory has only sixteen logical source
// numbers. In particular a Delta port numbered 20 must not alias port 4.
struct Inputs {
  patchbay::Id keys = 0, grid = 1, delta = 2;
  uint8_t lane(patchbay::Id origin) const {
    if (origin == patchbay::none) return patchbay::none;
    if (origin == keys) return Played;
    if (origin == grid) return Grid;
    return origin == delta ? uint8_t(Delta) : patchbay::none;
  }
};

inline bool capture(Memory &memory, mini::Frame start, const patchbay::Block &block, unsigned frames,
                    Inputs ports = {}) {
  if (block.kind != patchbay::Kind::midi || block.dropped || block.count > patchbay::maxEvents ||
      ports.keys == ports.grid || ports.keys == ports.delta || ports.grid == ports.delta) {
    memory.gap();
    return false;
  }
  for (unsigned i = 0; i < block.count; ++i) {
    const auto &e = block.events[i];
    const auto lane = ports.lane(e.origin);
    if (lane == patchbay::none || e.cable || e.offset >= frames) {
      memory.gap();
      return false;
    }
    const auto f = start + e.offset;
    if (!memory.receive(f, mini::Tick(f) * ticks, {e.status, e.a, e.b, lane})) return false;
  }
  return true;
}

// The cut is a view into an unmodified eight-bar take. These three phrases
// are monophonic with explicit releases. Refuse ambiguous or partial pairs.
struct Line {
  struct Note {
    mini::Frame at, off;
    mini::Id onId, offId;
    mini::Midi start, end;
  };
  Note notes[4]{};
  bool read(const mini::Take<64> &take, Lane lane) {
    const mini::Frame start = lane == Played ? 0 : lane == Grid ? 2 * barFrames : 4 * barFrames;
    const auto last = start + (lane == Delta ? 1 : 2) * barFrames;
    unsigned n = 0;
    bool held = false;
    for (size_t i = 0; i < take.size(); ++i) {
      const auto &r = *take.row(i);
      const auto &g = r.event;
      const auto &m = g.message;
      if (m.source != lane || g.frame < start || g.frame > last) continue;
      if (g.frame == last && !held) break;
      if (n >= 4 || g.direct) return false;
      auto &note = notes[n];
      if (!held && m.on()) {
        note = {g.frame - start, 0, r.id, 0, m, {}};
        held = true;
      } else if (held && m.off() && note.start.a == m.a &&
                 (note.start.status & 15) == (m.status & 15) && g.frame > start + note.at) {
        note.off = g.frame - start;
        note.offId = r.id;
        note.end = m;
        ++n;
        held = false;
      } else
        return false;
    }
    return n == 4 && !held;
  }

  // Never clear a user's clip to make room. Preserve even gates extending
  // to a bar line. Record IDs for later edits in the headless sequencer.
  bool place(mini::Sequencer &seq, mini::Target dest, mini::Id (&ids)[4]) const {
    if (seq.transport().playing || seq.rows() > mini::maxRows - 4) return false;
    for (int i = 0; i < seq.rows(); ++i) {
      mini::Row row{};
      if (!seq.row(i, row) || (row.target.track == dest.track && row.target.slot == dest.slot))
        return false;
    }
    for (int i = 0; i < 4; ++i) {
      auto r = seq.add(dest, event(i));
      if (!r) {
        while (i)
          seq.erase(ids[--i]);
        return false;
      }
      ids[i] = r.id;
    }
    return true;
  }
  mini::Event event(int i) const {
    auto &n = notes[i];
    return {mini::Tick(n.at) * ticks, mini::Tick(n.off - n.at) * ticks, n.start};
  }
};

// Copy only the two phrases into an answer score. Keep the captured releases
// and IDs. Reverse who leads at the second bar. Never write into Memory.
inline bool trade(const mini::Take<64> &source, mini::Take<16> &score) {
  score.reset(2 * barFrames);
  for (auto lane : {Played, Grid}) {
    Line line;
    if (!line.read(source, lane)) return false;
    for (const auto &note : line.notes) {
      const bool answer = (note.at < barFrames) == (lane == Played);
      const unsigned shift = answer ? barFrames / 4 : 0;
      for (auto id : {note.onId, note.offId}) {
        auto f = (id == note.onId ? note.at : note.off) + shift;
        auto m = id == note.onId ? note.start : note.end;
        auto g = mini::Gesture::midi({f, mini::Tick(f) * ticks, m, mini::Port::Playback, 0, id});
        if (!score.add(g, id)) return false;
      }
    }
  }
  return true;
}
} // namespace r125
