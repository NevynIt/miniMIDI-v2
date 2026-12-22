#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
namespace tide {
// A sector-aligned RIFF with a 512-byte header and 262144 stereo PCM24 frames.
// All arithmetic is integer. The generator is independent of request order.
constexpr char dir[] = "M8B39F4A";
constexpr char wave[] = "M8B39F4A/TIDE.WAV", patch[] = "M8B39F4A/Tide.dspreset";
constexpr unsigned frames = 262144, bytes = 512 + frames * 6, burst = 8192;
constexpr char preset[] =
    "<DecentSampler>\n"
    " <groups volume=\"-3dB\" attack=\"0.003\" release=\"0.070\">\n"
    "  <group><sample path=\"TIDE.WAV\" rootNote=\"60\" loNote=\"36\" "
    "hiNote=\"90\"/></group>\n"
    " </groups>\n"
    "</DecentSampler>\n";
constexpr unsigned small = sizeof preset - 1;
inline void le(uint8_t *p, uint32_t v, unsigned n = 4) {
  for (unsigned i = 0; i < n; ++i)
    p[i] = uint8_t(v >> (8 * i));
}
inline void header(uint8_t *p) {
  memset(p, 0, 512);
  memcpy(p, "RIFF", 4);
  le(p + 4, bytes - 8);
  memcpy(p + 8, "WAVEfmt ", 8);
  le(p + 16, 16);
  le(p + 20, 1, 2);
  le(p + 22, 2, 2);
  le(p + 24, 48000);
  le(p + 28, 288000);
  le(p + 32, 6, 2);
  le(p + 34, 24, 2);
  memcpy(p + 36, "JUNK", 4);
  le(p + 40, 460);
  memcpy(p + 504, "data", 4);
  le(p + 508, bytes - 512);
}
inline int tri(uint32_t phase) {
  unsigned a = phase >> 16;
  return int(a < 32768 ? a : 65535 - a) - 16384;
}
inline void frame(uint8_t *p, unsigned n) {
  // A gently detuned C4 and a fifth, with a pluck and a long linear tail.
  const unsigned envelope = std::min(n * 4, (frames - n) >> 7);
  const int a = tri(n * 23409859u), b = tri(n * 23454132u),
            c = tri(n * 35085386u);
  le(p, uint32_t(((a * 3 + b + c) * int(envelope)) / 48), 3);
  le(p + 3, uint32_t(((b * 3 + a + c) * int(envelope)) / 48), 3);
}
inline bool generate(bool isPreset, unsigned pos, uint8_t *dst, unsigned n) {
  unsigned limit = isPreset ? small : bytes;
  if (pos > limit || n > limit - pos)
    return false;
  if (isPreset) {
    memcpy(dst, preset + pos, n);
    return true;
  }
  if (pos < 512) {
    uint8_t h[512];
    header(h);
    auto k = std::min(n, 512 - pos);
    memcpy(dst, h + pos, k);
    dst += k;
    pos += k;
    n -= k;
  }
  if (!n)
    return true;
  unsigned first = (pos - 512) / 6, shift = (pos - 512) % 6;
  while (n) {
    uint8_t f[6];
    frame(f, first++);
    auto k = std::min(n, 6 - shift);
    memcpy(dst, f + shift, k);
    dst += k;
    n -= k;
    shift = 0;
  }
  return true;
}
constexpr unsigned seed = 0x138140u;
inline unsigned randomOffset(unsigned &s) {
  s ^= s << 13;
  s ^= s >> 17;
  s ^= s << 5;
  return 512 + 512 * (s % ((bytes - 512 - 2048) / 512 + 1));
}
inline unsigned interleaved(unsigned i) {
  return 512 + (i % 4) * 384 * 1024 + (i / 4) * 2048;
}
} // namespace tide
