#pragma once
#include "rack.hpp"
namespace dsp {
struct Cell {
  int part = 0, buffer = -1, at = 0;
  bool inside(Rack::Write w) const {
    return part == w.part && buffer == w.buffer && at >= w.first && at - w.first < w.count;
  }
  double read(Rack &) const;
};
struct Stop {
  Cell cell;
  int pc = -1, op = 0; // 0 unconditional, 1..6 = != < <= > >=, 7 any write, 8 changed
  // 9 attack, 10 CC threshold, 11 overflow, 12 voice assignment, 13 release
  double test = 0;
};
class Debugger {
public:
  enum Result { Boundary, Count, Breakpoint, Watchpoint, Faulted };
  explicit Debugger(Rack &rack);
  ~Debugger();
  Rack &rack;
  std::vector<Stop> stops;
  Cell follow{-2};
  int last = -1, writer = -1, pc = -1, event = -1;
  bool external = false;
  bool begin(int n, const float *const *inputs, std::span<const Event> list);
  // Stops refer to absolute offsets in this block. A negative limit is open.
  Result drive(int stepLimit, int frameLimit, bool armed, bool skipCurrent = false,
               bool live = false);
  void clear() {
    last = writer = pc = event = -1;
    external = false;
  }

private:
  void observe(Rack::Write, int, bool);
};
} // namespace dsp
