#include "D06/final/contract.hpp"
#include "D12/final/contract.hpp"
#include "path.cpp"
#include <cassert>
#include <cstdio>
#ifndef __wasm__
#include <atomic>
#include <thread>
#endif
using namespace minimidi::timing;
using processing::Result;
// A new consumer: flag a discontinuity between a lookbehind and a prepared
// cell.
template <class T> struct Edge {
  T &track;
  int tap;
  int diff = 0;
  Result run(Block b) noexcept {
    if (!track.advance(b))
      return Result::fault;
    auto a = track.read(tap), z = track.read(1);
    if (!a || !z)
      return Result::invalid;
    diff = int(z->sample[0]) - a->sample[31];
    return Result::ok;
  }
};
void schedule() {
  Track<Pcm, 4, 1> shortRing;
  Ring longRing;
  Pcm a[4], b[8];
  assert(shortRing.prepare(a) && longRing.prepare(b));
  shortRing.edit(1)->sample[0] = 10;
  longRing.edit(-3)->sample[31] = 7;
  Edge<decltype(shortRing)> x{shortRing, -1};
  Edge<Ring> y{longRing, -3};
  Entry calls[] = {Entry::bind<&decltype(x)::run>(x, 20),
                   Entry::bind<&decltype(y)::run>(y, 20)};
  Plan plans[] = {{144000000, 48000, 39, 0, 20, 20, calls, {}}};
  Core cores[1];
  assert(!Core::prepare(cores, plans));
  plans[0].pb = 40;
  assert(Core::prepare(cores, plans));
  unsigned cycles = 0;
  auto tick = [&](Block n) {
    return cores[0].tick(n, [&]() { return ++cycles; });
  };
  auto r = tick(0);
  assert(r.accepted && !r.failed && x.diff == 10 && y.diff == -7);
  x.tap = -3;
  assert(tick(1).failed);
  x.tap = -1;
  assert(!tick(2).failed);
  constexpr distributed::Reservation lanes[] = {{1, 1, 1}, {2, 1, 2}};
  static_assert(distributed::fits(3, lanes) && !distributed::fits(1, lanes));
}
void transfer() {
  Ring r;
  Pcm s[8];
  assert(r.prepare(s, 6));
  auto tx = r.borrow(-4);
  assert(tx.data && r.read(-4) && !r.edit(-4) && r.edit(1));
  assert(!r.advance(7) && !r.receive(1).data && r.current() == 6);
  assert(r.complete(tx.ticket, true) && r.advance(7));
  auto rx = r.receive(1);
  assert(rx.data && !r.read(1) && !r.edit(1) && !r.complete(tx.ticket, true));
#ifndef __wasm__
  std::atomic<bool> done{false};
  std::thread worker([p = rx.data, &done] {
    for (auto &v : p->sample)
      v = 42;
    done.store(true, std::memory_order_release);
  });
  while (!done.load(std::memory_order_acquire))
    std::this_thread::yield();
  worker.join();
#else
  for (auto &v : rx.data->sample)
    v = 42;
#endif
  assert(r.complete(rx.ticket, true) && r.read(1)->sample[31] == 42);
  auto bad = r.receive(1);
  assert(bad.data && r.complete(bad.ticket, false) && !r.read(1)->sample[31]);
  r.edit()->sample[0] = 3;
  assert(r.advance(15));
  for (auto &c : s)
    for (auto v : c.sample)
      assert(!v);
}
int main() {
  schedule();
  transfer();
  // v1 USB capture/playback independent cursor schedule at 1 ms.
  unsigned in = 0, out = 5;
  Ring taps;
  Pcm cells[8];
  assert(taps.prepare(cells, 6));
  for (unsigned step = 0; step < 24; step++) {
    uint64_t us = 6000 + step * 1000;
    assert(in == ((us / 1000 + 2) & 7));
    assert(out == ((6 + step / 2 - 1) & 7));
    assert(taps.advance(6 + step));
    assert(taps.edit(2) == cells + in);
    int delta = int((out + 8 - ((6 + step) & 7)) & 7);
    if (delta > 3)
      delta -= 8;
    assert(taps.read(delta) == cells + out);
    taps.edit(2)->sample[0] = step + 1;
    assert(taps.read(delta)->sample[0] == cells[out].sample[0]);
    in = (in + 1) & 7;
    if (step % 2)
      out = (out + 1) & 7;
  }
  Pcm s[8]{};
#if MODE == 2
  alignas(64) mm_cell c[8];
  mm_arena arena;
  Owner t;
  assert(mm_init(&arena, c, 8) && mm_bind(&arena, &t, 8, 3, 6));
  auto value = [&](int i) { return c[i].pcm[31]; };
  mm_write w{};
  assert(mm_writer(&t, &w));
  for (int i = 0; i < 8; i++)
    mm_output(&w, i - 6)[31] = 100 + i;
  mm_output(&w, 3)[31] = 12000;
  mm_publish(&w);
  (void)s;
#else
#if MODE == 0
  Owner t{s, 6};
#else
  Owner t;
  assert(t.prepare(s, 6) && !t.read(-5) && !t.edit(4));
#endif
  for (int i = 0; i < 8; i++)
    s[i].sample[31] = 100 + i;
#if MODE == 1
  t.edit(3)->sample[31] = 12000;
#else
  s[1].sample[31] = 12000;
#endif
  auto value = [&](int i) { return s[i].sample[31]; };
#endif
  for (unsigned n = 6; n < 16; n++) {
#if MODE == 0
    if (n != 6)
      s[(n + 3) & 7] = {};
    t.now = n;
#elif MODE == 1
    assert(t.advance(n));
#else
    assert(mm_advance(&t, n));
#endif
    if (n == 10)
      assert(job(&t, -1, -6000) == 18000);
    printf("%u", n);
    for (int j = 0; j < 8; j++)
      printf(",%d", value(j));
    puts("");
  }
}
