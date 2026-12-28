// Fixed 32-frame replay kernel. One shared waveform and separate phase cells.
#include <cstdint>
extern "C" void tone(unsigned *phase, unsigned step, const std::int16_t *wave,
                     std::int16_t *out) {
  for (unsigned f = 0; f < 32; ++f) {
    out[f] = wave[*phase >> 8];
    *phase = (*phase + step) & 8191;
  }
}
extern "C" void sum_pair(const std::int16_t *a, const std::int16_t *b,
                         std::int16_t *out) {
  for (unsigned f = 0; f < 32; ++f)
    out[f] = (int(a[f]) + b[f]) / 2;
}
extern "C" unsigned tactile(unsigned beat) { return beat % 4 == 0 ? 2 : 1; }
