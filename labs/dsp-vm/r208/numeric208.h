#ifndef MM_NUMERIC208_H
#define MM_NUMERIC208_H
#include <float.h>
#include <stdint.h>
#if FLT_RADIX != 2 || FLT_MANT_DIG != 24 || defined(__FAST_MATH__)
#error Requires binary32 without fast math
#endif
#define MM208_VERSION 1
// R159 Fixed16. Widen before saturating. Multiply rounds ties toward +infinity.
static inline int16_t mm208_sat(int32_t x) {
  return (int16_t)(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
}
static inline int16_t mm208_add(int16_t a, int16_t b) {
  return mm208_sat((int32_t)a + b);
}
static inline int16_t mm208_sub(int16_t a, int16_t b) {
  return mm208_sat((int32_t)a - b);
}
static inline int32_t mm208_product(int16_t x, int16_t y) {
  int32_t n = (int32_t)x * y + 16384;
  return n >= 0 ? n / 32768 : -1 - ((-1 - n) / 32768);
}
static inline int16_t mm208_mul(int16_t a, int16_t b) {
  return mm208_sat(mm208_product(a, b));
}
static inline int16_t mm208_signed(uint32_t x) {
  return (int16_t)((int32_t)((x & 65535u) ^ 32768u) - 32768);
}
// Atlas packed 256-point Q15 table. High half is signed next-minus-current.
static inline int16_t mm208_lookup(const uint32_t *table, uint32_t phase) {
  uint32_t pair = table[phase >> 24];
  return mm208_sat(
      mm208_signed(pair) +
      mm208_product(mm208_signed(pair >> 16), (int16_t)((phase >> 9) & 32767)));
}
static inline float mm208_clip(float v) {
  return v != v ? 0.f : v > 1.f ? 1.f : v < -1.f ? -1.f : v;
}
static inline float mm208_float(int16_t x) { return (float)x * 0x1p-15f; }
// R159 encode rounds halfway away from zero. Compare residual before conversion.
static inline int16_t mm208_fixed(float x) {
  float scaled = mm208_clip(x) * 32768.f;
  int32_t whole = (int32_t)scaled;
  float frac = scaled - (float)whole;
  return mm208_sat(whole + (frac >= .5f) - (frac <= -.5f));
}
static inline float mm208_gain(float x, float gain) {
  return mm208_clip(x * gain);
}
#endif
