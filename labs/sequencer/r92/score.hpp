#pragma once
#include "mini/memory.hpp"

namespace relay {
constexpr unsigned bar = 92160, cut = bar, end = 9 * bar, ask = end + 96;
constexpr int bpm = 125000; // 48 kHz. Eight complete bars after a one-bar lead-in.
enum Source : uint8_t { Keys, Pads, Dial, sources };
constexpr const char *names[] = {"Keys", "Pads", "Dial"};
struct Input {
  unsigned at;
  mini::Midi midi;
  bool pressure;
};

// The immutable synthetic score belongs to the test player, outside Memory.
// Equal-offset ties within a source preserve written order.
struct Score {
  Input events[420]{};
  unsigned size = 0;
  constexpr void put(unsigned at, Source source, int type, int a, int b, bool stress = false) {
    unsigned i = size++;
    while (i && events[i - 1].at > at) {
      events[i] = events[i - 1];
      --i;
    }
    events[i] = {at, {uint8_t(type), uint8_t(a), uint8_t(b), source}, stress};
  }
  constexpr Score() {
    // Enough old traffic to wrap the 128-row ring while all eight bars fit.
    for (unsigned i = 0; i < 100; ++i)
      put(401 + i * 701, Keys, 176, 1, i);
    put(cut - 900, Keys, 192, 12, 0);
    put(cut - 800, Keys, 176, 64, 127);
    put(cut - 500, Keys, 144, 57, 78);
    put(cut - 120, Keys, 128, 57, 0);
    put(cut - 2, Keys, 144, 62, 93);
    put(cut - 2, Pads, 144, 62, 35);
    put(cut - 1, Dial, 176, 64, 127);
    put(cut, Dial, 192, 117, 0);
    put(cut + 17, Keys, 128, 62, 0);
    put(cut + 54, Keys, 176, 64, 0);
    put(cut + 55, Pads, 144, 62, 0);
    put(cut + 56, Dial, 176, 64, 0);
    for (unsigned i = 0; i < 160; ++i)
      put(cut + 180 + i * 67, Keys, 176, 1, i % 128, true);

    constexpr int lead[] = {62, 65, 69, 72, 74, 72, 69, 65};
    constexpr int bass[] = {38, 41, 43, 45, 46, 45, 43, 38};
    for (unsigned i = 0; i < 8; ++i) {
      unsigned f = cut + i * bar;
      if (i == 4) {
        put(f, Keys, 128, 60, 0); // disconnected in the default patch
        put(f, Pads, 192, 27, 0);
        put(f, Pads, 176, 74, 91);
      }
      if (i == 5) put(f, Pads, 128, 60, 0);
      put(f, Dial, 176, 71, 107 - i * 6);
      for (unsigned j = 0; j < 3; ++j) {
        int n = lead[i] + (j == 1 ? 3 : j == 2 ? 7 : 0);
        unsigned a = f + (j == 0 ? 0 : j == 1 ? 17413 : 46063);
        put(a, Keys, 144, n, 97 - j * 13);
        put(a + (j == 2 ? 22941 : 12530), Keys, 128, n, 0);
        int k = bass[i] + (j == 1 ? 12 : 0);
        unsigned b = f + (j == 0 ? 0 : j == 1 ? 34571 : 69120);
        put(b, Pads, 144, k, 104 - j * 9);
        put(b + (j ? 9811 : 16670), Pads, 128, k, 0);
      }
      if (i == 3 || i == 4) put(f + bar - 1, i == 3 ? Keys : Pads, 144, 60, 103);
    }
    put(end - 1, Pads, 144, 67, 83);
    put(end, Pads, 128, 67, 0); // first event of the next bar
    put(end + 1, Dial, 176, 71, 1);
  }
};
inline constexpr Score score{};
} // namespace relay
