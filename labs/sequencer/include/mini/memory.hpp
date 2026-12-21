#pragma once
#include "performance.hpp"

namespace mini {

// State at a cut is metadata, never a set of synthetic deliveries. In addition
// to the R47 opening, remember the strikes that were released under CC64.
struct MemoryState : Opening {
  HeldKeys<24> sustained;
  bool complete() const { return held.complete && sustained.complete; }

  void observe(const Gesture &g) {
    const auto &m = g.message;
    const auto channel = m.status & 15;
    auto same = [&](const auto &key) {
      return key.midi.source == m.source && (key.midi.status & 15) == channel;
    };
    if (m.off() && m.source < 16 && (pedal[m.source] & portBit(channel))) {
      // Match the same oldest strike as HeldKeys::observe.
      for (size_t i = 0; i < held.count; ++i) {
        const auto &k = held.keys[i];
        if (!same(k) || k.midi.a != m.a || k.port != g.port || k.track != g.track) continue;
        if (sustained.count < 24)
          sustained.keys[sustained.count++] = k;
        else
          sustained.complete = false;
        break;
      }
    } else if ((m.status & 240) == 176 && m.a == 64 && m.b < 64) {
      size_t n = 0;
      for (size_t i = 0; i < sustained.count; ++i)
        if (!same(sustained.keys[i])) sustained.keys[n++] = sustained.keys[i];
      sustained.count = n;
    }
    Opening::observe(g);
  }
};

template <size_t Rows> struct Phrase {
  MemoryState opening{};
  Window window{};
  Take<Rows> take;

  // A fresh digital receiver can start from opening. The owner chooses this
  // explicitly. Replay never feeds back into the Memory input by itself.
  template <class Send> void replay(Frame from, Frame until, Send send) const {
    take.visit(from, until,
               [&](const TakeRow &r) { send(r.event.frame - from, r.id, r.event.message); });
  }
};

// Optional MIDI destination. The owner sends ONLY the merged, routed block
// here. There is no global observer, route mask, record arm or implicit thru.
// Logical source numbers 0..15 identify distinct endpoints (including cable).
template <size_t Rows = 128> class Memory {
  Retrospective<MemoryState, Rows> history;
  MemoryState live{};
  uint64_t writes_ = 0;
  bool ready = false;
  bool lost = false;

public:
  static constexpr const char *name = "Memory";
  static constexpr size_t capacity = Rows;

  // Begin on a known downbeat. Call boundary before any input on that frame.
  void begin(PlayedBar at) {
    live = {};
    live.milliBpm = at.milliBpm;
    history.begin(at, live);
    writes_ = 0;
    ready = true;
    lost = false;
  }
  void boundary(PlayedBar b) {
    if (!ready || lost) return;
    live.milliBpm = b.milliBpm;
    history.boundary(b, live);
  }
  // An upstream loss can invalidate the opening keys of later bars too.
  // Wait for a deliberate new start. Unpatching a cable is not a loss.
  void gap() {
    lost = true;
    history.gap();
  }
  bool receive(Frame frame, Tick position, Midi m) {
    if (!ready || lost) return false;
    auto g = Gesture::midi({frame, position, m, Port::Direct, 0, 0});
    if (m.source >= 16 || !history.push(g)) {
      gap();
      return false;
    }
    ++writes_;
    live.observe(g);
    if (!live.complete()) {
      gap();
      return false;
    }
    return true;
  }
  uint64_t writes() const { return writes_; }
  uint64_t overwritten() const { return history.overwritten(); }
  Window inspect() const { return history.inspect(); }

  // Call between windows. A failed recovery leaves the previous phrase intact.
  template <size_t N> Window keepEight(Phrase<N> &dest) const {
    auto w = history.recover(dest.take, dest.opening);
    if (w.status == Recovery::Ready) dest.window = w;
    return w;
  }
};
} // namespace mini
