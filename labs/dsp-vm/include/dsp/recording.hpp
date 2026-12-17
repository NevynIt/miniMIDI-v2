#pragma once
#ifndef DSP_CORE_ONLY
#include "debug.hpp"
#include <deque>
namespace dsp {
// Native host recorder. Keep this on an offline host or a dedicated capture
// thread. The browser has its own rolling input store around the same Debugger.
class Recording {
public:
  struct Block {
    std::vector<uint8_t> state;
    std::vector<Event> events;
    std::array<std::vector<float>, Channels> input;
    std::vector<double> values;
    std::vector<float> audio;
    unsigned frames;
    size_t bytes() const;
  };
  explicit Recording(Rack &r, unsigned duration = 5, size_t bytes = 16 * 1024 * 1024)
      : debug(r), limit(bytes), window(size_t(duration) * r.hz) {}
  ~Recording() { audition(true); }
  // Seek and subsequent stepping simulate external effects. Only an explicit
  // audition or a fresh live capture enables callbacks again.
  void audition(bool enabled) {
    for (auto &p : debug.rack.parts)
      p.vm->replay = !enabled;
  }
  Debugger debug;
  std::vector<Cell> watches;
  bool capture(unsigned n, const float *const *inputs, std::span<const Event> events = {});
  const Block &block(size_t i) const { return blocks.at(i); }
  size_t size() const { return blocks.size(); }
  size_t used() const { return memory; }
  // Pass -1 to replay to the end of the chosen block.
  bool seek(size_t block, int step = -1, size_t branch = 0);
  bool fork(Cell, double, bool raw = false);
  size_t selected() const { return selectedBranch; }

private:
  struct Edit {
    size_t block;
    unsigned step;
    Cell cell;
    double value;
    bool raw;
  };
  std::deque<Block> blocks;
  size_t limit, window, memory = 0, frames = 0, index = 0, selectedBranch = 0;
  std::vector<std::vector<Edit>> branches{1};
};
} // namespace dsp
#endif
