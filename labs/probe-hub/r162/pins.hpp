#pragma once
#include "hat.hpp"
namespace hat {
// MOSI, SCK, CS, DC, RST, BL then K1 K2 K3 U D L R Center.
// IDs >= 32 are MCP23008 inputs, never MCU GPIO.
struct Pins {
  Byte out[6], keys[8];
  constexpr uint32_t mask() const {
    uint32_t r = 0;
    for (auto p : out)
      r |= 1u << p;
    for (auto p : keys)
      if (p < 32)
        r |= 1u << p;
    return r;
  }
  constexpr bool distinct() const {
    uint64_t r = 0;
    for (auto p : out) {
      if (p >= 32 || (r >> p & 1))
        return false;
      r |= 1ull << p;
    }
    for (auto p : keys) {
      if (p >= 40 || (r >> p & 1))
        return false;
      r |= 1ull << p;
    }
    return true;
  }
};
constexpr Pins contacts = {{19, 23, 24, 22, 13, 18},
                           {40, 38, 36, 31, 35, 29, 37, 33}};
constexpr Pins linuxStock = {{10, 11, 8, 25, 27, 24},
                             {21, 20, 16, 6, 19, 5, 26, 13}};
constexpr Pins linuxPcm = {{10, 11, 8, 25, 27, 24},
                           {23, 22, 16, 6, 17, 5, 26, 13}};
constexpr Pins rpDirect = {{11, 10, 8, 25, 27, 24},
                           {21, 20, 16, 6, 19, 15, 26, 13}};
constexpr Pins rpAdapter = {{11, 10, 8, 12, 13, 14},
                            {32, 33, 34, 35, 36, 37, 38, 39}};
// Physical 1..40 in Waveshare schematic sheet 1, BCM legend vs J4 nets.
// -1 marks power, ground or the unused index 0.
constexpr int8_t bcmHeader[] = {-1, -1, -1, 2,  -1, 3,  -1, 4,  14, -1, 15,
                                17, 18, 27, -1, 22, 23, -1, 24, 10, -1, 9,
                                25, 11, 8,  -1, 7,  0,  1,  5,  -1, 6,  12,
                                13, -1, 19, 16, 26, 20, -1, 21};
constexpr int8_t j4Header[] = {-1, -1, -1, 2,  -1, 3,  -1, 14, 4,  -1, 5,
                               17, 18, 27, -1, 22, 23, -1, 24, 11, -1, 12,
                               25, 10, 8,  -1, 7,  0,  1,  15, -1, 6,  9,
                               13, -1, 19, 16, 26, 20, -1, 21};
constexpr bool headerMatches(const int8_t (&header)[41], const Pins &pins) {
  for (int i = 0; i < 6; i++)
    if (header[contacts.out[i]] != pins.out[i])
      return false;
  for (int i = 0; i < 8; i++)
    if (header[contacts.keys[i]] != pins.keys[i])
      return false;
  return true;
}
static_assert(headerMatches(bcmHeader, linuxStock) &&
              headerMatches(j4Header, rpDirect));
constexpr uint32_t sd = 15u << 18, j2 = 3u << 6,
                   hdmi = (255u << 22) | (1u << 16) | 12u, bus = 255u << 8,
                   pcm = 15u << 18, i2c = 3u << 4;
static_assert(linuxStock.distinct() && linuxPcm.distinct() &&
              rpAdapter.distinct());
static_assert((rpDirect.mask() & sd) == (14u << 18) &&
              (rpDirect.mask() & j2) == (1u << 6));
static_assert(!(rpAdapter.mask() & (sd | j2 | hdmi | i2c | 3u)) &&
              (rpAdapter.mask() & bus));
static_assert((linuxStock.mask() & pcm) == (14u << 18) &&
              !(linuxPcm.mask() & pcm));
} // namespace hat
