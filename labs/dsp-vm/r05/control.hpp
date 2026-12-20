#pragma once
#include "mapping.hpp" // numeric bindings generated from bindings.json
#include <cstdint>

namespace sweep {
using Frame = uint64_t;
enum Input : uint8_t { Sweep, Colour, CC74, Knob };
struct Write {
  Frame frame;
  uint32_t order;
  int16_t raw;
  Input input;
};
struct Values {
  int16_t colour, feedback, pan;
  bool operator==(const Values &) const = default;
};

// Nearest integer, signed ties away from zero. Products fit 32 bits for these domains.
constexpr int nearest(int n, int d) { return (n + (n < 0 ? -d / 2 : d / 2)) / d; }
constexpr int16_t map(int x, int lo, int hi, int a, int b) {
  return nearest(a * (hi - x) + b * (x - lo), hi - lo);
}
constexpr Values fan(int x) {
  return {map(x, low, high, colour0, colour1), map(x, low, high, feedback0, feedback1),
          map(x, low, high, pan0, pan1)};
}
constexpr bool valid(const Write &w) {
  if (w.input == Sweep || w.input == Colour)
    return low <= w.raw && w.raw <= high;
  return (w.input == CC74 || w.input == Knob) && 0 <= w.raw && w.raw <= 127;
}
// An output-specific edit leaves the other two lanes (including their ramps) alone.
constexpr void apply(Values &v, Write w) {
  switch (w.input) {
  case Sweep:
    v = fan(w.raw);
    break;
  case Knob:
    v = fan(map(w.raw, 0, 127, low, high));
    break;
  case Colour:
    v.colour = map(w.raw, low, high, direct0, direct1);
    break;
  case CC74:
    v.colour = map(w.raw, 0, 127, direct0, direct1);
    break;
  }
}

struct Ramp {
  int16_t start, goal;
  uint16_t elapsed = slew;
  int16_t read() const { return elapsed == slew ? goal : map(elapsed, 0, slew, start, goal); }
  void set(int16_t value) {
    start = read();
    goal = value;
    elapsed = 0;
  }
  int16_t tick() {
    if (elapsed < slew)
      ++elapsed;
    return read();
  }
};
struct Linear {
  Ramp colour{0, fan(0).colour}, feedback{0, fan(0).feedback}, pan{0, fan(0).pan};
  void write(Write w) {
    Values v{};
    apply(v, w);
    colour.set(v.colour);
    if (w.input == Sweep || w.input == Knob) {
      feedback.set(v.feedback);
      pan.set(v.pan);
    }
  }
  Values tick() { return {colour.tick(), feedback.tick(), pan.tick()}; }
};
struct Hold {
  Values current = fan(0);
  void write(Write w) { apply(current, w); }
  Values tick() const { return current; }
};

// Each receiver owns its pending changes and current state. The transport has already
// selected this destination and converted the timestamp to its local frame clock.
struct Inbox {
  enum Result { accepted, invalid, late, full, duplicate };
  Write queue[capacity]{};
  unsigned count = 0;
  Result push(Write w, Frame firstUnrendered) {
    if (!valid(w))
      return invalid;
    if (w.frame < firstUnrendered)
      return late;
    unsigned i = 0;
    for (; i < count; ++i) {
      const auto &p = queue[i];
      if (p.frame == w.frame && p.order == w.order)
        return duplicate;
      if (p.frame > w.frame || (p.frame == w.frame && p.order > w.order))
        break;
    }
    if (count == capacity)
      return full;
    for (unsigned j = count; j > i; --j)
      queue[j] = queue[j - 1];
    queue[i] = w;
    ++count;
    return accepted;
  }
  // [base,base+n). Call consume at the exact offset, in order even for ties.
  template <class Consumer> unsigned drain(Frame base, unsigned n, Consumer consume) {
    unsigned used = 0;
    // A renderer that skipped a time window must not leave a stale head blocking later writes.
    while (used < count && queue[used].frame < base)
      ++used;
    const unsigned missed = used;
    while (used < count && queue[used].frame - base < n) {
      const auto &w = queue[used++];
      consume(unsigned(w.frame - base), w);
    }
    if (used) {
      count -= used;
      for (unsigned j = 0; j < count; ++j)
        queue[j] = queue[j + used];
    }
    return missed;
  }
};

// Receiver can consume a span directly, or materialise a window for multiple readers.
template <class State, class Reader>
unsigned render(Inbox &in, State &state, Frame base, unsigned n, Reader read) {
  unsigned i = 0;
  auto until = [&](unsigned end) {
    while (i < end)
      read(i++, state.tick());
  };
  auto missed = in.drain(base, n, [&](unsigned offset, Write w) {
    until(offset);
    state.write(w);
  });
  until(n);
  return missed;
}
} // namespace sweep
