#include "support.hpp"
using namespace studio;

// Four half-second pulses. Key numbers are phase increments above a
// 375 Hz base, so 0, 16, 32 form a just major triad in this instrument.
static float loop[96000];
template <Count N> static float *phrase() {
  Pcm wave{}, block{};
  for (int i = 0; i < 32; ++i)
    wave.sample[i] = 400 * (i < 8 ? i : i < 24 ? 16 - i : i - 32);
  Job<Player<N>> job;
  if (admit(job, {&wave, nullptr}, Player<N>::work) != Result::ok)
    return nullptr;
  constexpr Byte keys[][3] = {
      {0, 16, 32}, {8, 26, 44}, {16, 32, 56}, {8, 26, 44}};
  for (unsigned b = 0; b < 3000; ++b) {
    MidiWindow notes{};
    unsigned beat = b / 750, t = b % 750;
    if (t == 0 || t == 749) {
      for (auto key : keys[beat]) {
        if (notes.append(0, {0x90, key, Byte(t ? 0 : 100)}) != Delivery::ok) {
          job.stop();
          return nullptr;
        }
      }
    }
    if (job.pb(b, {notes, block}) != Result::ok) {
      discard(block);
      job.stop();
      return nullptr;
    }
    for (unsigned i = 0; i < 32; ++i) {
      unsigned f = t * 32 + i;
      float attack = f < 240 ? f / 240.f : 1.f;
      float decay = f < 23968 ? (23968 - f) / 23968.f : 0.f;
      loop[32 * b + i] = block.sample[i] * (attack * decay * decay / 32768.f);
    }
  }
  job.stop();
  return loop;
}
extern "C" float *render(int voices) {
  return voices == 1 ? phrase<1>() : voices == 3 ? phrase<3>() : nullptr;
}
