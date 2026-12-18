#pragma once
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <type_traits>

// Adapted from Jill's miniMIDI dsp/fpm.h, types.h and wave_logic_builtin.h.
// See NOTICE.md for attribution and differences.
namespace dsp {
static_assert(DSP_PRECISION == 16 || DSP_PRECISION == 32 || (!DSP_FIXED && DSP_PRECISION == 64));
static_assert(DSP_PHASE_BITS == 16 || DSP_PHASE_BITS == 32);
using Phase = std::conditional_t<DSP_PHASE_BITS == 16, uint16_t, uint32_t>;
using Word = std::conditional_t<DSP_PRECISION == 64, uint64_t, uint32_t>;
using Integer = std::conditional_t<DSP_PRECISION == 16, int16_t, int32_t>;
using Wide = std::conditional_t<DSP_PRECISION == 16, int32_t, int64_t>;
using Real = std::conditional_t<DSP_PRECISION == 64, double, float>;
using Sample = std::conditional_t<DSP_FIXED, Integer, Real>;
constexpr int bits = sizeof(Integer) * 8;
// Retain the original width/start-bit/sign description. Use ordinary ints
// for metadata so an intermediate width of 128 cannot wrap an int8_t.
template <int Width, int Start, bool Signed> struct Format {
  static constexpr int frac_bits = std::clamp(-Start, 0, Width - int(Signed));
  static constexpr int int_bits = Width - int(Signed) - frac_bits;
};
using Level = Format<bits, 1 - bits, true>;
using Coefficient = Format<bits, 3 - bits, true>;
static_assert(Level::frac_bits == bits - 1 && Coefficient::int_bits == 2);
constexpr Wide one = Wide(1) << Level::frac_bits;
constexpr double cycle = double(uint64_t(1) << DSP_PHASE_BITS);
constexpr uint8_t profile = DSP_PRECISION | (DSP_FIXED ? 128 : 0);

inline Integer saturate(Wide v) {
  return Integer(std::clamp(v, -one, one - 1));
}
inline Sample encode(double v) {
#if DSP_FIXED
  return saturate(Wide(std::round(std::clamp(v, -1., 1.) * one)));
#else
  return Sample(v);
#endif
}
inline Real decode(Sample v) {
  return DSP_FIXED ? Real(v) / Real(one) : Real(v);
}
inline Sample add(Sample a, Sample b) {
#if DSP_FIXED
  return saturate(Wide(a) + b);
#else
  return a + b;
#endif
}
inline Sample sub(Sample a, Sample b) {
#if DSP_FIXED
  return saturate(Wide(a) - b);
#else
  return a - b;
#endif
}
inline Sample scale(Sample a, Sample b) {
#if DSP_FIXED
#ifdef MM_STUDIO
  static_assert(DSP_FIXED && DSP_PRECISION==16);
  // Only (-1)*(-1) can overflow a rounded Q15 product.
  return std::min(32767,(int(a)*b+16384)>>15);
#else
  return saturate((Wide(a) * b + one / 2) >> (bits - 1));
#endif
#else
  return a * b;
#endif
}
inline Sample clip(Sample x) {
  return std::clamp(x, encode(-1), encode(1));
}
inline Sample fromWord(Word v) {
#if DSP_FIXED
  return std::bit_cast<Integer>(std::make_unsigned_t<Integer>(v));
#else
  return std::bit_cast<Sample>(v);
#endif
}
inline Word toWord(Sample v) {
#if DSP_FIXED
  return std::make_unsigned_t<Integer>(v);
#else
  return std::bit_cast<Word>(v);
#endif
}
inline Phase increment(double hz, double rate) {
  return Phase(uint64_t(std::round(std::clamp(hz / rate, 0., .5) * cycle)));
}
inline Phase advance(Phase phase, Phase step) {
  return Phase(phase + step);
}
inline Sample sine(Phase phase) {
  static constexpr Sample table[] = {
#include "sine.inc"
  };
  return table[phase >> (DSP_PHASE_BITS - 10)];
}
} // namespace dsp
