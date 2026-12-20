#pragma once
#include "project.hpp"
#include <cstring>
#include <memory>
#include <string>

// Text bridge for the native and WebAssembly lab. The MCU side only needs project.hpp.
namespace desktop {
inline std::string hex;
inline bool append(const void *src, unsigned n) {
  constexpr char digits[] = "0123456789abcdef";
  const auto *p = static_cast<const uint8_t *>(src);
  for (unsigned j = 0; j < n; ++j) {
    hex += digits[p[j] >> 4];
    hex += digits[p[j] & 15];
  }
  return true;
}
inline const char *cursor;
inline bool read(void *dst, unsigned n) {
  auto *p = static_cast<uint8_t *>(dst);
  while (n--) {
    int b = 0;
    for (int i = 0; i < 2; ++i) {
      const auto c = *cursor;
      if (c >= '0' && c <= '9')
        b = b * 16 + c - '0';
      else if (c >= 'a' && c <= 'f')
        b = b * 16 + c - 'a' + 10;
      else
        return false;
      ++cursor;
    }
    *p++ = uint8_t(b);
  }
  return true;
}
inline bool restore(mini::Sequencer &s, mini::CueTrack &track, const char *text) {
  if (std::strlen(text) > 2 * mini::score::maxBytes) return false;
  // Validate to the end before replacing any edits. This extra player is host-only.
  cursor = text;
  auto temp = std::make_unique<mini::Sequencer>();
  auto cues = std::make_unique<mini::CueTrack>();
  if (!mini::score::load(*temp, *cues, read) || *cursor) return false;
  cursor = text;
  return mini::score::load(s, track, read);
}
} // namespace desktop
