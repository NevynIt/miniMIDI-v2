#pragma once
#include <minimidi/processing.hpp>

namespace studio {
using namespace minimidi;
using namespace minimidi::processing;

// One prepared route per window. Keys identify distinct live obligations.
// A missing drum hit still chokes its predecessor.
struct Bank {
  const Pcm *tone;
  const Pcm *flip;
};
struct Lane {
  Byte key;
  unsigned phase;
  const Pcm *wave;
  Sample tick(unsigned gain, bool loop) noexcept {
    if (!wave || (!loop && phase >= 32))
      return 0;
    auto sample = wave->sample[loop ? (phase >> 8) & 31 : phase];
    phase += loop ? 64 + key : 1;
    return int(sample) * int(gain) / 127;
  }
};
template <Count N, bool drums = false> struct Player {
  static_assert(!drums || N == 1);
  static constexpr Work work{N, 0, 1, 1, 0, Entries::pb};
  using Setup = Bank;
  static bool valid(const Setup &b) noexcept { return b.tone; }
  struct Ports {
    const MidiWindow &notes;
    Pcm &out;
  };
  Voices<N> slots;
  Lane lanes[N];
  Byte gain = 127;
  Result process(const Setup &b, Block, const Ports &p) noexcept {
    unsigned e = 0;
    discard(p.out);
    for (unsigned f = 0; f < 32; ++f) {
      while (e < p.notes.size() && p.notes[e].offset == f) {
        auto m = p.notes[e++].message;
        if (m.status == 0xb0 && m.a == 7)
          gain = m.b;
        if (m.status != 0x80 && m.status != 0x90)
          continue;
        for (Count i = 0; i < N; ++i)
          if (slots.rank(i) && lanes[i].key == m.a)
            (void)slots.finish(i);
        if (m.release())
          continue;
        auto i = slots.vacant();
        if (i == N)
          i = slots.oldest([](Count) { return true; });
        lanes[i] = {m.a, 0, drums && m.a == 61 ? b.flip : b.tone};
        if (!slots.start(i))
          return Result::fault;
      }
      for (Count i = 0; i < N; ++i)
        if (slots.rank(i)) {
          p.out.add(f, lanes[i].tick(gain, !drums));
          if (drums && lanes[i].phase == 32)
            (void)slots.finish(i);
        }
    }
    return Result::ok;
  }
};

struct Fixed {
  struct Setup {};
  static bool valid(Setup) noexcept { return true; }
};
struct Soften : Fixed {
  static constexpr Work work{0, 0, 0, 1, 1, Entries::pb};
  struct Ports {
    const MidiWindow &in;
    MidiWindow &out;
  };
  Result process(Setup, Block, const Ports &p) noexcept {
    if (&p.in == &p.out)
      return Result::invalid;
    p.out.clear();
    for (unsigned i = 0; i < p.in.size(); ++i) {
      auto e = p.in[i];
      if (e.message.status == 0x90 && e.message.b > 64)
        e.message.b = 64;
      if (p.out.append(e.port, e.message, e.offset) != Delivery::ok)
        return Result::fault;
    }
    return Result::ok;
  }
};
struct Blend : Fixed {
  static constexpr Work work{0, 2, 1, 0, 0, Entries::pb};
  struct Ports {
    const Pcm &a;
    const Pcm &b;
    Pcm &out;
  };
  Result process(Setup, Block, const Ports &p) noexcept {
    for (unsigned i = 0; i < 32; ++i)
      p.out.sample[i] = (int(p.a.sample[i]) + p.b.sample[i]) / 2;
    return Result::ok;
  }
};
struct Echo {
  static constexpr Work work{0, 1, 1, 0, 0, Entries::pb};
  struct Setup {
    Pcm *history;
    unsigned blocks;
  };
  static bool valid(Setup s) noexcept {
    return s.history && s.blocks && s.blocks <= 1500;
  }
  struct Ports {
    const Pcm &in;
    Pcm &out;
  };
  unsigned cursor;
  Result process(Setup s, Block, const Ports &p) noexcept {
    auto &past = s.history[cursor];
    for (unsigned i = 0; i < 32; ++i) {
      auto dry = p.in.sample[i];
      p.out.sample[i] = dry;
      p.out.add(i, past.sample[i] / 2);
      past.sample[i] = dry;
    }
    if (++cursor == s.blocks)
      cursor = 0;
    return Result::ok;
  }
};
// Publish the latest signed stereo correlation numerator once per service.
struct Polarity {
  static constexpr Work work{0, 2, 0, 0, 0, Entries::both};
  using Setup = std::int64_t *;
  static bool valid(Setup s) noexcept { return s; }
  struct Ports {
    const Pcm &left;
    const Pcm &right;
  };
  std::int64_t sum;
  bool pending;
  Result process(Setup, Block, const Ports &p) noexcept {
    sum = 0;
    for (unsigned i = 0; i < 32; ++i)
      sum += std::int64_t(p.left.sample[i]) * p.right.sample[i];
    pending = true;
    return Result::ok;
  }
  Result step(Setup s) noexcept {
    if (!pending)
      return Result::idle;
    *s = sum;
    pending = false;
    return Result::ok;
  }
};
template <class P>
Result admit(Job<P> &j, const typename P::Setup &setup, Work budget) {
  constexpr auto w = P::work;
  if (w.rate != budget.rate || w.voices > budget.voices ||
      w.audioIn > budget.audioIn || w.audioOut > budget.audioOut ||
      w.midiIn > budget.midiIn || w.midiOut > budget.midiOut ||
      (budget.entries != Entries::both && w.entries != budget.entries))
    return Result::invalid;
  return j.prepare(setup);
}
} // namespace studio
