#include "voice.hpp"
#include "abi.hpp"
static_assert(FW_VERSION == 1 && FW_FRAMES == 32 && sizeof(Voice213) == 140);
extern "C" {
extern const int16_t wave213[8] = {0, 3000, 6000, 3000, 0, -3000, -6000, -3000};
volatile unsigned step213 = 1;
volatile unsigned blocks213;
void stop213(void *state) {
  auto &s = *static_cast<Voice213 *>(state);
  s.phase = s.level = s.gate = 0;
  for (auto &x : s.pcm)
    x = 0;
}
void init213(void *state) {
  blocks213 = 0;
  stop213(state);
}
uint32_t pulse213(void *state, const fw_block *b) {
  if (!state || !b || b->clock.frames != 32 || b->count > 4 ||
      (b->count && !b->events))
    return 0;
  auto &s = *static_cast<Voice213 *>(state);
  Sample35 dry[32];
  unsigned k = 0;
  auto step = step213;
  for (unsigned i = 0; i < 32; ++i) {
    while (k < b->count) {
      // Runner events contain no intra-block timestamp. Commands apply in order
      // at frame zero.
      auto m = b->events[k++];
      if ((m.status & 240) == 144)
        s.gate = m.b != 0;
      if ((m.status & 240) == 128)
        s.gate = 0;
    }
    dry[i] = wave213[(s.phase >> 4) & 7];
    s.phase += step;
    s.pcm[i] = 0;
  }
  Block35 ctx; ctx.env=&s.level;ctx.sum=s.pcm;ctx.held=s.gate;
  blocks213 = blocks213 + 1;
  return envelope(&ctx, dry);
}
}
