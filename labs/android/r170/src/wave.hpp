#pragma once
#include <cstdint>
#include <cstring>
#include <vector>
// Normalize Pocket PCM files to the Crossing stream layout. Keep the source
// rate when possible. The streaming player supports up to 96 kHz.
inline bool normalizeWave(std::vector<uint8_t> &b) {
  if (b.size() < 44 || memcmp(b.data(), "RIFF", 4) ||
      memcmp(b.data() + 8, "WAVE", 4))
    return false;
  auto u16 = [&](size_t i) {
    return unsigned(b[i]) | (unsigned(b[i + 1]) << 8);
  };
  auto u32 = [&](size_t i) { return u16(i) | (u16(i + 2) << 16); };
  size_t start = 0, bytes = 0;
  unsigned rate = 0, channels = 0, bits = 0;
  for (size_t i = 12; i + 8 <= b.size();) {
    unsigned n = u32(i + 4);
    if (n > b.size() - i - 8)
      return false;
    if (!memcmp(b.data() + i, "fmt ", 4)) {
      if (n < 16 || u16(i + 8) != 1)
        return false;
      channels = u16(i + 10);
      rate = u32(i + 12);
      bits = u16(i + 22);
    } else if (!memcmp(b.data() + i, "data", 4)) {
      start = i + 8;
      bytes = n;
    }
    i += 8ull + n + (n & 1);
  }
  if (!bytes || !channels || channels > 2 || rate < 4000 || rate > 192000 ||
      (bits != 16 && bits != 24))
    return false;
  unsigned stride = channels * (bits / 8);
  if (bytes % stride)
    return false;
  size_t count = bytes / stride;
  unsigned hz = std::min(rate, 96000u);
  size_t frames = (uint64_t(count) * hz + rate - 1) / rate;
  std::vector<uint8_t> w(44 + frames * channels * 2);
  memcpy(w.data(), "RIFF....WAVEfmt ", 16);
  auto put = [&](size_t at, unsigned v, int n = 4) {
    for (int j = 0; j < n; j++)
      w[at + j] = v >> (8 * j);
  };
  put(4, w.size() - 8);
  put(16, 16);
  put(20, 1, 2);
  put(22, channels, 2);
  put(24, hz);
  put(28, hz * channels * 2);
  put(32, channels * 2, 2);
  put(34, 16, 2);
  memcpy(w.data() + 36, "data", 4);
  put(40, w.size() - 44);
  for (size_t i = 0; i < frames; i++)
    for (unsigned c = 0; c < channels; c++) {
      size_t a = i * uint64_t(rate) / hz,
             z = std::min(count, (i + 1) * uint64_t(rate) / hz);
      int sum = 0;
      for (auto j = a; j < z; j++)
        sum += int16_t(u16(start + j * stride + (c + 1) * (bits / 8) - 2));
      put(44 + 2 * (i * channels + c), sum / int(z - a), 2);
    }
  b.swap(w);
  return true;
}
