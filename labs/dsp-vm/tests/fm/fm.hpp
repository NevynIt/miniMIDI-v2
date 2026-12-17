#pragma once
#include "layout.hpp"
#include <cstdint>

namespace fm {
using Sample = int16_t;
using Word = uint32_t;
struct Bank {
  Word r[count];
};
static_assert(count == 21 && sizeof(Bank) == 84);
inline int clamp(int x) { return x < -32768 ? -32768 : x > 32767 ? 32767 : x; }
inline int mul(int a, int b) { return clamp((a * b + 16384) >> 15); }

// The accumulator always has 32 bits. Weight precision and rounding are
// independent.
template <unsigned Bits, bool Round, bool Packed>
inline int lookup(Word phase) {
  static_assert(Bits == 15 || Bits == 24);
  unsigned i = phase >> 24;
  int f = int((phase & 0xffffffu) >> (24 - Bits));
  int a, d;
  if constexpr (Packed) {
    auto pair = packed[i];
    a = Sample(pair & 65535u);
    d = int32_t(pair) >> 16;
  } else {
    a = guard[i];
    d = guard[i + 1] - a;
  }
  constexpr int half = Round ? (1 << (Bits - 1)) : 0;
  if constexpr (Bits == 15)
    return a + ((d * f + half) >> Bits);
  return a + int((int64_t(d) * f + half) >> Bits);
}

// A caller passes the base of its contiguous group. Every offset is a constant.
template <unsigned Algorithm, unsigned Bits, bool Round, bool Packed>
inline Sample next(Word *r) {
  static_assert(Algorithm == 5 || Algorithm == 1 || Algorithm == 32);
  auto op = [&](int base, int mod) __attribute__((always_inline)) {
    Word phase = r[base] + (Word(mod) << 16);
    r[base] += r[base + 1];
    return mul(lookup<Bits, Round, Packed>(phase), Sample(r[base + 2]));
  };
  int fb = mul(clamp(Sample(r[last]) + Sample(r[prior])), Sample(r[feedback]));
  int v6 = op(op6_phase, fb);
  r[prior] = r[last];
  r[last] = uint16_t(v6);
  int v5 = op(op5_phase, Algorithm == 32 ? 0 : v6);
  int v4 = op(op4_phase, Algorithm == 1 ? v5 : 0);
  int v3 = op(op3_phase, Algorithm == 32 ? 0 : v4);
  int v2 = op(op2_phase, 0);
  int v1 = op(op1_phase, Algorithm == 32 ? 0 : v2);
  if constexpr (Algorithm == 32)
    return clamp(clamp(clamp(clamp(clamp(v1 + v2) + v3) + v4) + v5) + v6);
  if constexpr (Algorithm == 5)
    return clamp(clamp(v1 + v3) + v5);
  return clamp(v1 + v3);
}
} // namespace fm
