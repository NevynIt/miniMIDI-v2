#include "bridge.cpp"
#include "drums.hpp"
#include <cassert>
#include <cstdio>
#include <limits>

int main() {
  using namespace apc::map;
  static_assert(sizeof(Picker) <= 32);
  assert(mapHit(-1) == -1 && mapHit(7) == -1 && mapHit(40) == -1);
  // One monotonic clock per pair, even across a 32-bit millisecond wrap.
  Picker p;
  p.input(Input::Strategy, 1, UINT32_MAX - 40);
  p.input(Input::Pedal, 1, UINT32_MAX - 19);
  assert(p.input(Input::Shift, 1, 19) == Opened);
  assert(p.input(Input::Reset, 0, 20) == Cancelled);
  for (unsigned i = 8; i < 40; i++) {
    const auto hit = strike(i);
    for (unsigned k = 0; k < 8; k++) {
      Drums synth;
      assert(synth.hit(k, hit.voice, hit.velocity));
      bool sounded = false;
      for (unsigned j = 0; j < 32000; j++)
        sounded |= synth.sample() != 0;
      assert(sounded);
    }
  }
  int op, value, expected;
  unsigned time, flags;
  while (std::scanf("%d", &op) == 1) {
    if (op < 0) {
      picker = {};
      continue;
    }
    assert(std::scanf("%d%u%u", &value, &time, &flags) == 3);
    assert(choose(op, value, time) == flags);
    for (int i = 0; i < 10; i++) {
      assert(std::scanf("%d", &expected) == 1);
      assert(mapValue(i) == expected);
    }
  }
  return std::feof(stdin) ? 0 : 1;
}
