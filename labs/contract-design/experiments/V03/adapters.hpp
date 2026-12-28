#pragma once
#include "D03R/final/contract.hpp"

namespace chain {
using namespace minimidi;
using namespace minimidi::processing;

// A score page has already been resolved to one block by its owner.
struct Page {
  const Event *rows;
  unsigned count;
};
inline bool admitted(unsigned left, unsigned right) {
  return MidiWindow::fits(left, right);
}
struct Local {
  struct Setup {};
  static constexpr bool valid(Setup) { return true; }
};
struct Emit : Local {
  static constexpr Work work{0, 0, 0, 0, 1, Entries::pb};
  struct Ports {
    Page page;
    MidiWindow &out;
  };
  Result process(Setup, Block, const Ports &p) noexcept {
    if (!admitted(p.page.count, 0) || (p.page.count && !p.page.rows))
      return Result::invalid;
    p.out.clear();
    for (unsigned i = 0; i < p.page.count; i++) {
      const Event &e = p.page.rows[i];
      if (p.out.append(e.port, e.message, e.offset) != Delivery::ok)
        return Result::fault;
    }
    return Result::ok;
  }
};
struct Split : Local {
  static constexpr Work work{0, 0, 0, 1, 2, Entries::pb};
  struct Ports {
    const MidiWindow &in;
    MidiWindow &a, &b;
  };
  Result process(Setup, Block, const Ports &p) noexcept {
    if (&p.a == &p.b || &p.a == &p.in || &p.b == &p.in)
      return Result::invalid;
    for (unsigned i = 0; i < p.in.size(); i++)
      if (p.in[i].port > 1)
        return Result::invalid;
    return p.a.select(p.in, 0) == Delivery::ok &&
                   p.b.select(p.in, 1) == Delivery::ok
               ? Result::ok
               : Result::fault;
  }
};
struct Join : Local {
  static constexpr Work work{0, 0, 0, 2, 1, Entries::pb};
  struct Ports {
    const MidiWindow &a, &b;
    MidiWindow &out;
  };
  Result process(Setup, Block, const Ports &p) noexcept {
    return p.out.merge(p.a, p.b) == Delivery::ok ? Result::ok : Result::invalid;
  }
};
// Monophonic audition voice, one configured route/channel per job.
struct Voice {
  static constexpr Work work{1, 0, 1, 1, 0, Entries::pb};
  struct Setup {
    Byte port, channel;
    const unsigned *pitch;
  };
  static bool valid(Setup s) { return s.channel < 16 && s.pitch; }
  struct Ports {
    const MidiWindow &in;
    Pcm &out;
  };
  unsigned phase = 0, step = 0;
  int key = -1, level = 0;
  bool pedal = false, down = false;
  Result process(const Setup &s, Block, const Ports &p) noexcept {
    unsigned i = 0;
    for (unsigned k = 0; k < 32; k++) {
      while (i < p.in.size() && p.in[i].offset == k) {
        const auto &e = p.in[i++];
        const auto &m = e.message;
        if (e.port != s.port || (m.status & 15) != s.channel)
          continue;
        if (m.release()) {
          if (m.a == key) {
            down = false;
            if (!pedal)
              level = 0;
          }
        } else if (m.status >> 4 == 9) {
          key = m.a;
          down = true;
          level = m.b * 48;
          phase = 0;
          step = s.pitch[m.a];
        } else if (m.status >> 4 == 11 && m.a == 64) {
          pedal = m.b >= 64;
          if (!pedal && !down)
            level = 0;
        }
      }
      int ramp = int(phase >> 23);
      p.out.sample[k] =
          std::int16_t(level * ((ramp < 256 ? ramp : 511 - ramp) - 128) / 128);
      phase += step;
    }
    return Result::ok;
  }
};
} // namespace chain
