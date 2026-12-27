#pragma once
#include "D03R/final/contract.hpp"
#include "synth.h"
namespace voices {
using namespace minimidi;
using namespace minimidi::processing;
struct Table {
  uint32_t wave[256], pitch[128];
};
extern const Table shared;
struct Action {
  Byte key, velocity, fresh, tail;
};
struct State {
  uint32_t phase;
  uint16_t level;
  int16_t pole;
};
struct Bus {
  Action *actions;
  int32_t *sum;
};
extern "C" void sound(State &, const Table &, Action &, int32_t *) noexcept;

// The PB takes a prepared slice of the owner's command array.
// Exclusive ordered accumulation, no other reader until the mix is complete.
template <unsigned Width> struct Bank {
  struct Setup {
    const Table *table;
  };
  using Ports = Bus;
  static constexpr Work work{Width, 0, 1, 0, 0, Entries::pb};
  State state[Width]{};
  static bool valid(Setup s) { return s.table; }
  Result process(Setup s, Block, Ports p) noexcept {
    if (!p.actions || !p.sum)
      return Result::invalid;
    for (unsigned i = 0; i < Width; i++)
      if (p.actions[i].velocity)
        sound(state[i], *s.table, p.actions[i], p.sum);
    return Result::ok;
  }
};
using Entry = uint32_t (*)(void *, uint64_t, const void *);
template <unsigned N, unsigned W> struct Dispatch {
  static_assert(N <= 8 && (W == 1 || W == N));
  Job<Bank<W>> jobs[N / W];
  bool prepare() {
    for (auto &j : jobs)
      if (j.prepare({&shared}) != Result::ok)
        return false;
    return true;
  }
  void stop() {
    for (auto &j : jobs)
      j.stop();
  }
  __attribute__((noinline)) bool run(Entry call, Block b, Action *a, Pcm &dst) {
    int32_t sum[32]{};
    for (unsigned i = 0; i < N / W; i++) {
      Bus ports{a + i * W, sum};
      if (call(&jobs[i], b, &ports) != unsigned(Result::ok)) {
        discard(dst);
        return false;
      }
    }
    for (unsigned i = 0; i < 32; i++)
      dst.sample[i] = mm208_sat(sum[i]);
    return true;
  }
};
// Mono per key, ordered channel one events. Count stolen note debts FIFO.
template <unsigned N> struct Owner {
  Voices<N> slots{};
  Action action[N]{};
  uint16_t debt[128]{};
  unsigned steals{};
  bool apply(const MidiWindow &w) {
    for (unsigned k = 0; k < w.size(); k++) {
      const auto &e = w[k];
      const auto &m = e.message;
      if (e.port || e.offset)
        return false;
      if (m.status != 144 && m.status != 128)
        continue;
      if (m.release() && debt[m.a]) {
        --debt[m.a];
        continue;
      }
      unsigned i = 0;
      while (i < N &&
             (!slots.rank(i) || action[i].tail || action[i].key != m.a))
        ++i;
      if (m.release()) {
        if (i < N)
          action[i].tail = 1;
        continue;
      }
      if (i == N)
        i = slots.vacant();
      if (i == N)
        i = slots.oldest([this](unsigned j) { return action[j].tail; });
      if (i == N)
        i = slots.oldest([](unsigned) { return true; });
      if (slots.rank(i)) {
        ++steals;
        if (!action[i].tail) {
          auto &d = debt[action[i].key];
          if (d == 65535)
            return false;
          ++d;
        }
      }
      if (!slots.start(i))
        return false;
      action[i] = {m.a, m.b, 1, 0};
    }
    return true;
  }
  void retire() {
    for (unsigned i = 0; i < N; i++)
      if (!action[i].velocity && slots.rank(i))
        (void)slots.finish(i);
  }
};
} // namespace voices
