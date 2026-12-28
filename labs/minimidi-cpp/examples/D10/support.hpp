#pragma once
#include <minimidi/native.hpp>
namespace bench {
using namespace minimidi;
using namespace minimidi::processing;
namespace pkg = minimidi::native;

extern "C" Sample pulse(unsigned phase, unsigned width) noexcept;
struct Voice {
  static constexpr Work work{1, 0, 1, 0, 0, Entries::pb};
  struct Setup {
    unsigned step, width;
  };
  struct Ports {
    Pcm &out;
  };
  unsigned phase = 0;
  static bool valid(Setup s) noexcept {
    return s.step && s.step <= 128 && s.width && s.width < 256;
  }
  Result process(Setup s, Block, const Ports &ports) noexcept {
    for (auto &x : ports.out.sample) {
      x = pulse(phase, s.width);
      phase = (phase + s.step) & 255;
    }
    return Result::ok;
  }
};

// Count transitions through zero, ignoring runs of exact silence.
struct Crossings {
  static constexpr Work work{0, 1, 0, 0, 0, Entries::pb};
  struct Setup {
    unsigned *count;
  };
  struct Ports {
    const Pcm &input;
  };
  int sign = 0;
  static bool valid(Setup s) noexcept { return s.count; }
  Result process(Setup s, Block, const Ports &ports) noexcept {
    unsigned changes = 0;
    for (auto x : ports.input.sample)
      if (x) {
        int current = x > 0 ? 1 : -1;
        if (sign && current != sign)
          ++changes;
        sign = current;
      }
    *s.count = changes;
    return Result::ok;
  }
};
using Synth = Job<Voice>;
using Meter = Job<Crossings>;

// Offline selection. Caller separately audits linked bytes and actual arenas.
template <class JobType, unsigned N>
constexpr pkg::Error admit(pkg::Rows<pkg::Module> modules,
                           const pkg::Pool &pool, const pkg::Image &image,
                           unsigned availableCells) {
  auto e = pkg::check(pool.host, modules);
  if (e != pkg::Error::ok)
    return e;
  if (pkg::cells(sizeof(JobType)) > availableCells / N)
    return pkg::Error::space;
  return pool.fits(image);
}
} // namespace bench
