// Re-synthesize the actual commit trace with the same fixed C++ as the host
// oracle. Only integer schedule data crosses into WebAssembly. No device or
// executable import.
#include <cstdint>
#include <emscripten/emscripten.h>
static int16_t pcm133[16000 * 48];
#define CAPTURE_ATLAS(k, j, x) pcm133[48 * (k) + (j)] = static_cast<int16_t>(x)
#include "part.hpp"
struct Change133 {
  uint32_t tick, id;
};
static Change133 schedule[131];
extern "C" EMSCRIPTEN_KEEPALIVE Change133 *schedule133() { return schedule; }
extern "C" EMSCRIPTEN_KEEPALIVE int16_t *replay133(uint32_t hash) {
  tour::Music take{};
  unsigned index = 0;
  for (unsigned k = 0; k < 16000; k++) {
    auto &p = take.p;
    p.retire();
    while (index < 131 && schedule[index].tick == k) {
      const auto id = schedule[index++].id;
      if (id >= atlas::Programs)
        return nullptr;
      unsigned slot = 0;
      while (slot < r35::Pages && p.bank.slots[slot].voices)
        ++slot;
      if (slot >= r35::Pages)
        return nullptr;
      p.bank.slots[slot].object = id + 2;
      p.bank.current = slot;
    }
    take.audio(k, 100, 6);
  }
  return index == 131 && take.hash == hash ? pcm133 : nullptr;
}
