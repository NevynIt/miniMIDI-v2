// Run after the Pico build to check the assembled state machine and wave.
#include "wave.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#define PICO_NO_HARDWARE 1
#include "duplex.pio.h"

int main() {
  using namespace r01;
  unsigned allowed = 0;
  for (unsigned db = 0; db <= 128; ++db) {
    if (!valid(db)) {
      assert(!sample(12 + fade, db));
      continue;
    }
    ++allowed;
    assert(db >= 40 && db <= 72 && db % 4 == 0);
    assert(!sample(0, db) && !sample(frames - 1, db) && !sample(frames, db));
    for (unsigned shifted = 0; shifted < 2; ++shifted) {
      unsigned half = shifted ? 20 : 24;
      assert(!sample(0, db, shifted) && !sample(frames - 1, db, shifted));
      int32_t highest = 0;
      for (unsigned n = 0; n < frames; n++) {
        auto a = std::abs(sample(n, db, shifted));
        if (a > highest)
          highest = a;
        if (n >= fade && n < frames - fade - 24)
          assert(sample(n, db, shifted) == -sample(n + half, db, shifted));
        assert(a <= 83887);
      }
      assert(highest == peak(db));
      assert(std::abs(20 * std::log10(highest / 8388608.0) + db) < 0.01);
    }
  }
  assert(allowed == 9);
  // Interpret the instructions used here. Check Philips WS one clock ahead,
  // both clocks from one SM, no held word after the last FIFO value.
  unsigned pc = 0, y = 30, x = 0, cycles = 0, bits = 0, pulls = 0, osr = 0,
           word = 0;
  uint32_t fifo[] = {0x00123400, 0x00123400, 0xfffffa00, 0xfffffa00};
  for (unsigned slot = 0; slot < 10; slot++) {
    for (unsigned done = pulls; pulls == done;) {
      auto code = duplex_program_instructions[pc];
      unsigned side = (code >> 11) & 3, delay = (code >> 8) & 7,
               op = code & 0xe0ff;
      assert((side & 1) == ((cycles % 4) >= 2));
      assert(cycles < 1280);
      pc = (pc + 1) % (duplex_wrap + 1);
      if (op == 0x6001) {
        assert(cycles % 4 == 0 && (side >> 1) == (((bits + 1) / 32) & 1));
        word = (word << 1) | (osr >> 31);
        osr <<= 1;
        bits++;
      } else if (op == 0x4001)
        assert(cycles % 4 == 2);
      else if (op == 0x0080 || op == 0x0087) {
        if (y--)
          pc = op & 31;
      } else if (op == 0xe05e)
        y = 30;
      else if (op == 0x8080) {
        osr = pulls < 4 ? fifo[pulls] : x;
        pulls++;
      } else
        assert(false);
      cycles += 1 + delay;
    }
    assert(bits == 32 * (slot + 1) && cycles == 128 * (slot + 1));
    assert(word == ((slot && slot <= 4) ? fifo[slot - 1] : 0));
  }
  puts("Both frequencies, levels, fades, WS, slot length, stereo words and "
       "zero fallback OK");
}
