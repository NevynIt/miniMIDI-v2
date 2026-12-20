#include "order.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>

using namespace unison;

namespace {
Ordered::Notice logbook[64];
unsigned n;
void onNotice(const Ordered::Notice &item) {
  assert(n < 64);
  logbook[n++] = item;
}

struct Rig {
  Engine engine;
  Ordered order{onNotice};
  Bridge bridge{engine, &order};

  Rig() { n = 0; }

  void begin(uint32_t slot, Edit edit = Edit::None) {
    assert(bridge.edit(edit) == Error::ok);
    assert(bridge.begin(slot, nullptr) == Error::ok);
  }
  void send(unsigned pc, uint32_t serial, uint32_t midi = 0xb04000) {
    auto &p = bridge.owners().ports[pc];
    assert(bridge.send(Input::Send, {p.generation, serial, uint8_t(pc), p.path,
                                     uint8_t(midi >> 16), uint8_t(midi >> 8),
                                     uint8_t(midi)}) == Error::ok);
  }
  void finish() { assert(bridge.render() == Error::ok); }
};

void permutations() {
  unsigned order[] = {1, 2, 3, 4, 5};
  unsigned trials = 0;
  do {
    // All five events may appear in any order, including a delayed first
    // strike. Number the stream explicitly when the endpoint binds.
    Rig r;
    for (unsigned src : {0, 1})
      r.order.expect(src, 1);
    const uint32_t notes[] = {0,        0x903c60, 0xb0407f,
                              0x803c13, 0xb04000, 0x904360};
    for (unsigned t = 0; t < 5; ++t) {
      r.begin(t);
      r.send(0, order[t], notes[order[t]]);
      r.send(1, order[4 - t], notes[order[4 - t]]);
      r.finish();
    }
    assert(n == 10 && r.bridge.gates() == 3 && r.bridge.attacks == 4);
    unsigned last[2]{};
    for (unsigned j = 0; j < n; ++j) {
      auto &x = logbook[j];
      assert(x.packet.serial == ++last[x.packet.source]);
      assert(x.waited <= 4);
    }
    for (unsigned src : {0, 1})
      assert(!r.order.pending(src) && last[src] == 5);
    ++trials;
  } while (std::next_permutation(order, order + 5));
  assert(trials == 120);
}

void independent() {
  Rig r;
  r.begin(0);
  for (unsigned i : {0, 1})
    r.send(i, 1, 0x903c60);
  r.finish();
  r.begin(1);
  for (unsigned src : {0, 1})
    for (unsigned j = 3; j <= 6; ++j)
      r.send(src, j);
  r.finish();
  assert(r.order.pending(0) == 4 && r.order.pending(1) == 4);
  r.begin(2);
  r.send(0, 7);
  r.send(0, 2, 0x803c00);
  r.finish();
  assert(r.bridge.outcome(0).result == Ordered::Overflow);
  assert(!r.order.pending(0) && r.order.pending(1) == 4 &&
         r.bridge.gates() == 2);
  r.begin(3);
  r.send(0, 7, 0x903c60);
  r.finish();
  // Remove only the fixed TDM input while it has a full wait queue.
  auto &w = r.engine.edit();
  assert(w.online(r.bridge.player(1), false) == Error::ok);
  assert(r.engine.submit() == Error::ok);
  r.begin(4);
  r.finish();
  assert(r.bridge.gates() == 1 && !r.order.pending(1));
  assert(logbook[n - 1].result == Ordered::Cancelled);
}

void cable() {
  Rig r;
  r.begin(0);
  r.send(0, 1, 0x903c60);
  r.send(1, 1, 0x903c60);
  r.finish();
  const Cable cable{r.bridge.player(1), r.bridge.ports().guest[1]};
  for (unsigned k : {1u, 2u}) {
    assert(r.engine.edit().set(cable, k == 2) == Error::ok);
    assert(r.engine.submit() == Error::ok);
    r.begin(k);
    r.finish();
    assert(r.bridge.gates() == 3 && r.bridge.count() == 0);
    assert(r.order.through(1) == 1 && r.bridge.owners().ports[1].generation == 1);
  }
  r.begin(3);
  r.send(1, 2, 0x803c00);
  r.finish();
  assert(r.bridge.gates() == 1);
}

void crossings() {
  Rig r;
  r.begin(0);
  r.send(0, 1, 0x903c60);
  r.finish();
  // Delay serial 2 on USB, then 3 on TDM, switch back while both are missing.
  r.order.seal(0, 2);
  r.begin(1, Edit::Move);
  r.finish();
  r.order.seal(0, 3);
  r.begin(2, Edit::Back);
  r.send(0, 4);
  assert(r.bridge.send(Input::Arrival, {2, 3, 0, r48::TDM, 0xb0, 64, 0}) ==
         Error::ok);
  assert(r.bridge.send(Input::Arrival, {1, 2, 0, r48::USB, 0x80, 60, 0}) ==
         Error::ok);
  r.finish();
  assert(!r.bridge.gates() && n == 4);
  for (unsigned i = 0; i < n; ++i)
    assert(logbook[i].packet.serial == i + 1);
  assert(logbook[1].packet.path == r48::USB &&
         logbook[1].result == r48::Release);
  assert(logbook[2].packet.path == r48::TDM &&
         logbook[3].packet.generation == 3);

  // Three unresolved moves exceed the two historical ranges.
  r.order.seal(0, 5);
  r.begin(3, Edit::Move);
  r.finish();
  r.order.seal(0, 6);
  r.begin(4, Edit::Back);
  r.finish();
  r.order.seal(0, 7);
  r.begin(5, Edit::Move);
  r.finish();
  assert(logbook[4].result == Ordered::HistoryFull &&
         logbook[5].result == Ordered::Gap);
  assert(r.order.through(0) == 5);
  for (unsigned k = 6; k <= 21; k++) {
    r.begin(k);
    r.finish();
  }
  assert(r.order.through(0) == 7);
}

void limits() {
  Rig r;
  // Slot subtraction stays valid over clock wrap. The release misses the
  // deadline, so it must never silence the new strike at serial 4.
  const uint32_t t = UINT32_MAX - 10;
  r.begin(t);
  r.send(0, 1, 0x903c60);
  r.send(0, 3);
  r.finish();
  for (unsigned k = 1; k <= Ordered::Wait; k++) {
    r.begin(t + k);
    r.finish();
  }
  assert(n == 3 && logbook[1].result == Ordered::Gap &&
         logbook[2].waited == 16);
  r.begin(t + 17);
  r.send(0, 4, 0x903c60);
  r.send(0, 2, 0x803c00);
  r.send(0, 4, 0x803c00);
  r.send(0, 0);
  r.send(0, 5, 0xb00123);
  r.finish();
  assert(r.bridge.outcome(1).result == Ordered::Expired);
  assert(r.bridge.outcome(2).result == r48::Duplicate);
  assert(r.bridge.outcome(3).result == r48::Invalid &&
         r.bridge.outcome(4).result == r48::Invalid);
  assert(r.bridge.gates() == 1 && r.order.through(0) == 4);
  r.begin(t + 18);
  r.send(0, 5, 0x903c00);
  r.send(1, 1);
  r.send(1, UINT32_MAX);
  r.finish();
  r.begin(t + 34);
  r.finish();
  assert(!r.bridge.gates() && r.order.through(1) == UINT32_MAX);
  assert(logbook[n - 2].skipped == UINT32_MAX - 2);
}
} // namespace

int main() {
  permutations();
  independent();
  cable();
  crossings();
  limits();
  puts("120 bidirectional permutations, independent full queues, detach, two "
       "cuts, overload, wrap and expiry passed");
}
