#pragma once
#include "taps.hpp"
#include <algorithm>
#include <cstring>

// C++17. One forward pass per output, without heap or file ownership.
// Use in the foreground with the player stopped. No device I/O here.
namespace r142 {
struct Form {
  uint32_t offset, frames, rate;
  unsigned bits, channels;
};
struct Target {
  unsigned octaves; // pitch copies at unchanged output rate
  unsigned down;    // separate sample-rate division by 2^down
  bool mono, half;  // optional equal-weight mix and extra +6 semitones
};
struct Layout {
  uint32_t frames, rate, channels, bytes;
};
inline Layout layout(Form src, Target t) {
  if (!src.frames || !src.rate || src.rate > 192000 ||
      (src.bits != 16 && src.bits != 24) ||
      (src.channels != 1 && src.channels != 2) || t.octaves > 3 || t.down > 2 ||
      src.rate % (1u << t.down) ||
      src.frames > (UINT32_MAX - src.offset) / (src.bits / 8 * src.channels))
    return {};
  auto n = src.frames;
  for (unsigned i = 0; i < t.octaves + t.down; i++)
    n = (n + 1) / 2;
  if (t.half)
    n = uint32_t(((uint64_t(n) << 30) + 1518500249) / 1518500250);
  unsigned ch = t.mono ? 1 : src.channels;
  if (n > (UINT32_MAX - 512) / (ch * 2))
    return {};
  return {n, src.rate >> t.down, ch, 512 + n * ch * 2};
}
inline void put16(uint8_t *p, unsigned v) {
  p[0] = uint8_t(v);
  p[1] = uint8_t(v >> 8);
}
inline void put32(uint8_t *p, unsigned v) {
  put16(p, v);
  put16(p + 2, v >> 16);
}
inline void header(uint8_t *p, Layout out) {
  memset(p, 0, 512);
  memcpy(p, "RIFF", 4);
  put32(p + 4, out.bytes - 8);
  memcpy(p + 8, "WAVEfmt ", 8);
  put32(p + 16, 16);
  put16(p + 20, 1);
  put16(p + 22, out.channels);
  put32(p + 24, out.rate);
  put32(p + 28, out.rate * out.channels * 2);
  put16(p + 32, out.channels * 2);
  put16(p + 34, 16);
  memcpy(p + 36, "JUNK", 4);
  put32(p + 40, 460);
  memcpy(p + 504, "data", 4);
  put32(p + 508, out.bytes - 512);
}
struct Pair {
  int16_t l, r;
};
struct Filter {
  Pair ring[64];
  unsigned seen, next, frac;
  void reset() {
    memset(ring, 0, sizeof ring);
    seen = frac = 0;
    next = 31;
  }
  bool push(Pair &v, bool half, unsigned channels, unsigned &clipped) {
    ring[seen & 63] = v;
    if (seen++ != next)
      return false;
    auto weights = taps[half ? 1 + (frac >> 24) : 0];
    int l = 8192, r = 8192;
    for (unsigned j = 0; j < 63; j++) {
      const auto &p = ring[(next + j - 62) & 63];
      l += p.l * weights[j];
      if (channels == 2)
        r += p.r * weights[j];
    }
    auto rounded = [&](int acc) {
      int a = acc >> 14;
      if (a > 32767 || a < -32768)
        clipped++;
      return int16_t(std::clamp(a, -32768, 32767));
    };
    v = {rounded(l), rounded(r)};
    if (half) {
      frac += 1518500250; // round(sqrt(2) * 2^30)
      next += frac >> 30;
      frac &= (1u << 30) - 1;
    } else
      next += 2;
    return true;
  }
};
struct Prepare {
  alignas(4) uint8_t input[2048], output[2048];
  Filter stages[6];
  unsigned consumed, produced, clipped;
  // read(byte offset from start of file, buffer, exact bytes)
  // write(transient buffer, exact bytes). Stop on the first failure.
  template <class Read, class Write, class Service>
  bool convert(Form src, Target t, Read read, Write write, Service service,
               unsigned block = 2048) {
    consumed = produced = clipped = 0;
    auto out = layout(src, t);
    if (!out.bytes || !block || block > sizeof input || !service())
      return false;
    unsigned depth = t.octaves + t.down + unsigned(t.half);
    for (unsigned j = 0; j < depth; j++)
      stages[j].reset();
    header(output, out);
    unsigned used = 512, pos = 0, limit = 0;
    const unsigned size = src.frames * src.channels * (src.bits / 8);
    auto sample = [&](int16_t &x) {
      uint8_t b[3];
      for (unsigned j = 0; j < src.bits / 8; j++) {
        if (pos == limit) {
          limit = std::min<unsigned>(block, size - consumed);
          if (!limit || !service() ||
              !read(src.offset + consumed, input, limit))
            return false;
          consumed += limit;
          pos = 0;
        }
        b[j] = input[pos++];
      }
      const unsigned a = src.bits == 24 ? 1 : 0;
      // Match R12 exactly, including its discarded low byte on packed PCM24.
      x = int16_t(b[a] | unsigned(b[a + 1]) << 8);
      return true;
    };
    for (unsigned i = 0; produced < out.frames; i++) {
      if (!(i % 32) && !service())
        return false;
      Pair v{};
      if (i < src.frames) {
        if (!sample(v.l) || (src.channels == 2 && !sample(v.r)))
          return false;
        if (t.mono && src.channels == 2)
          v.l = int16_t((int(v.l) + v.r) / 2);
      }
      // Trailing zeros flush symmetric group delays, never extend the file.
      unsigned j = 0;
      for (; j < depth; j++)
        if (!stages[j].push(v, t.half && j + 1 == depth, out.channels, clipped))
          break;
      if (j < depth)
        continue;
      put16(output + used, v.l);
      if (out.channels == 2)
        put16(output + used + 2, v.r);
      used += 2 * out.channels;
      produced++;
      if (used == sizeof output || produced == out.frames) {
        if (!service() || !write(output, used))
          return false;
        used = 0;
      }
    }
    return consumed == size && service();
  }
};
static_assert(sizeof(Prepare) <= 6144);
} // namespace r142
