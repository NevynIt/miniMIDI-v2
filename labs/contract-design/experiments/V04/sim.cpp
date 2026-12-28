#include "range.hpp"
using namespace v04;
using Byte = unsigned char;
constexpr unsigned blocks = 4096, total = blocks * 64;
static Byte media[total];
static Byte pattern(unsigned i) {
  return Byte((i * 37u) ^ (i >> 9) ^ (i >> 16));
}
struct Clock {
  const Byte *src = nullptr;
  Byte *dst = nullptr;
  unsigned n = 0, left = 0, delay = 0, starts = 0;
  bool fault = false;
  bool free() { return !n; }
  template <class T> bool launch(T *data, std::uint64_t off, unsigned bytes) {
    if (!free() || off > total || bytes > total - off || bytes > 2048)
      return false;
    if constexpr (std::is_const_v<T>) {
      src = data;
      dst = media + off;
    } else {
      src = media + off;
      dst = data;
    }
    n = bytes;
    left = 6 + (++starts == 8 ? delay : 0);
    return true;
  }
  void tick() {
    if (left && !--left)
      for (unsigned i = 0; i < n; ++i)
        dst[i] = src[i];
  }
  bool retire(unsigned &bytes) {
    if (left)
      return false;
    bytes = fault ? n - 1 : n;
    n = 0;
    return true;
  }
};
struct Result {
  unsigned submits, completions, bytes, low, high, miss, polls, ticks, hash;
  unsigned level[20000];
};
static Result result;
template <bool sink, unsigned pages>
unsigned run(unsigned stall, unsigned cadence) {
  using W = Window<std::conditional_t<sink, const Byte, Byte>, 64, 32, pages>;
  static_assert(fits(W::batchBytes, total, sizeof media));
  W w(0, total);
  Clock d;
  d.delay = stall;
  Port port(w, d);
  auto &r = result;
  r = {};
  r.low = W::capacity;
  for (unsigned i = 0; i < total; i++)
    media[i] = sink ? 0 : pattern(i);
  unsigned used = 0;
  bool playing = sink;
  for (unsigned t = 0; t < 20000; t++) {
    d.tick();
    if (t % cadence == 0) {
      if (w.pending()) {
        ++r.polls;
        auto s = port.collect();
        if (s == Status::ok) {
          ++r.completions;
          r.bytes += 2048;
        } else if (s != Status::busy)
          return 0;
      }
      if (!w.pending() && port.submit() == Status::accepted)
        ++r.submits;
    }
    if (!playing && w.ready() == W::capacity)
      playing = true;
    if (playing && used < blocks) {
      unsigned level = w.ready();
      r.level[used + r.miss] = level;
      if (level < r.low)
        r.low = level;
      if (level > r.high)
        r.high = level;
      if (!level) {
        ++r.miss;
        continue;
      }

      auto p = w.front();
      for (unsigned i = 0; i < 64; i++) {
        Byte v = pattern(64 * used + i);
        if constexpr (sink)
          p[i] = v;
        else if (p[i] != v)
          return 0;
      }
      if (!w.advance())
        return 0;
      ++used;
    }
    if (w.done()) {
      if (used != blocks || r.bytes != total || r.submits != 128 ||
          r.completions != 128)
        return 0;
      r.ticks = t + 1;
      for (unsigned i = 0; i < total; i++) {
        if (media[i] != pattern(i))
          return 0;
        r.hash = r.hash * 31 + media[i];
      }
      return 1;
    }
  }
  return 0;
}
extern "C" unsigned replay(unsigned sink, unsigned pages, unsigned stall,
                           unsigned cadence) {
  if (sink > 1 || (pages != 2 && pages != 3) || cadence == 0 || cadence > 64 ||
      stall > 240)
    return 0;
  return sink ? (pages == 2 ? run<true, 2>(stall, cadence)
                            : run<true, 3>(stall, cadence))
              : (pages == 2 ? run<false, 2>(stall, cadence)
                            : run<false, 3>(stall, cadence));
}
extern "C" const Result *output() { return &result; }
#ifndef __wasm__
#include <cassert>
#include <cstdio>
int main() {
  using Scan = Window<Byte, 8, 64, 2>;
  static_assert(fits(Scan::batchBytes, 520, total) && !fits(4096, 8192, total));
  for (unsigned fault = 0; fault < 2; ++fault) {
    Scan w(0, 520);
    Clock d;
    d.fault = fault == 0;
    Port port(w, d);
    assert(port.submit() == Status::accepted && port.submit() == Status::busy);
    for (int i = 0; i < 6; i++)
      d.tick();
    assert(!w.ready() && !d.left);
    if (!fault) {
      assert(port.collect() == Status::failed && w.failed() && !w.front());
      continue;
    }
    assert(port.collect() == Status::ok && w.ready() == 64);
    assert(port.submit() == Status::accepted && d.n == 8);
    for (int i = 0; i < 6; i++)
      d.tick();
    assert(port.collect() == Status::ok && w.ready() == 65);
  }
  puts("sink,pages,stall,cadence,submit,complete,bytes,min_credit,max_credit,"
       "miss,polls,ticks,hash");
  for (unsigned s : {0u, 1u})
    for (unsigned p : {2u, 3u})
      for (unsigned gap : {0u, 60u, 120u})
        for (unsigned c : {1u, 8u, 40u}) {
          assert(replay(s, p, gap, c));
          auto r = result;
          printf("%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n", s, p, gap, c,
                 r.submits, r.completions, r.bytes, r.low, r.high, r.miss,
                 r.polls, r.ticks, r.hash);
        }
}
#endif
