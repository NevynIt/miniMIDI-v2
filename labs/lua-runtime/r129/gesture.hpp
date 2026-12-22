#pragma once
#include <cstdint>

// A single control owner calls these methods. No clock, MIDI or transport
// is owned here. One clip is 32 sixteenths of two independent 7-bit values.
namespace r129 {
using Byte = std::uint8_t;
using Id = std::uint32_t;
enum Lane : Byte { Tone, Send };
constexpr Byte absent = 255, both = 3;
constexpr unsigned steps = 32;
struct Clip {
  Byte lane[2][steps];
  constexpr Clip() : lane{} {
    for (auto &row : lane)
      for (auto &v : row)
        v = absent;
  }
  constexpr bool valid() const {
    bool found = false;
    for (auto &row : lane)
      for (auto v : row) {
        if (v == absent) continue;
        if (v > 127) return false;
        found = true;
      }
    return found;
  }
};
static_assert(sizeof(Clip) == 64);

class Motion {
  Clip clips[2];
  Id author = 0, rev = 0, last = 0;
  Byte bank = 0, lanes = 0;
  bool seen = false, due = false, dirty = false, backwards = false;
  Clip &scratch() { return clips[bank ^ 1]; }
  void discard() {
    author = 0;
    dirty = false;
  }

public:
  const Clip &saved() const { return clips[bank]; }
  const Clip &draft() const { return clips[bank ^ 1]; } // meaningful only during Learn
  Id revision() const { return rev; }
  Id owner() const { return author; }
  bool writing(Id source) const { return source && source == author; }
  bool reversed() const { return backwards; }
  Byte enabled() const { return lanes; }
  unsigned step() const { return last % steps; }

  // Optional preset. Load with the transport stopped, before the first edge.
  bool load(const Clip &c) {
    if (seen || author || !c.valid()) return false;
    clips[bank] = c;
    ++rev;
    return true;
  }
  void reverse(bool b) { backwards = b; }
  void recall(Byte mask = both) {
    if (rev) lanes |= mask & both;
  }
  void take(Lane lane) { lanes &= ~(1u << lane); }
  void stop() {
    discard();
    seen = due = backwards = false;
    lanes = 0;
  }
  bool cancel(Id source) {
    if (!writing(source)) return false;
    discard();
    return true;
  }

  // Call on a sixteenth boundary before the block's accepted hand edits.
  // A discontinuity discards an incomplete take. Never walk skipped steps.
  bool edge(Id absoluteStep) {
    if (seen && absoluteStep == last) return false;
    if (seen && absoluteStep != last + 1) discard();
    last = absoluteStep;
    seen = due = true;
    if (!author || step()) return false;
    const bool commit = dirty;
    if (commit) {
      bank ^= 1;
      ++rev;
      lanes = both;
    }
    discard();
    return commit;
  }

  // Begin immediately after edge() on the first step, before apply().
  bool learn(Id source) {
    if (!source || author || !due || step()) return false;
    scratch() = Clip{};
    author = source;
    dirty = false;
    return true;
  }
  // R93 applied-write semantics. The owner checks writing() before accepting
  // a remote turn, then records actual strip readback. Last change in bin wins.
  bool observed(Id source, Lane lane, Byte before, Byte actual) {
    if (!writing(source) || actual > 127 || actual == before) return false;
    scratch().lane[lane][step()] = actual;
    dirty = true;
    return true;
  }
  // After all hand edits and before render. An encoder takes just its lane
  // before the scheduled write. No synthetic edits on cancel or on recall.
  Byte apply(Byte &tone, Byte &send) {
    if (!due) return 0;
    due = false;
    if (author || !lanes) return 0;
    const unsigned i = backwards ? steps - 1 - step() : step();
    Byte mask = 0;
    for (unsigned l = 0; l < 2; ++l) {
      Byte v = saved().lane[l][i];
      if ((lanes & (1u << l)) && v != absent) {
        (l == Tone ? tone : send) = v;
        mask |= 1u << l;
      }
    }
    return mask;
  }
};
static_assert(sizeof(Motion) <= 152);
} // namespace r129
