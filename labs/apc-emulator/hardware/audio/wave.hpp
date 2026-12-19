#pragma once
#include <stdint.h>

namespace r01 {
constexpr unsigned fs = 48000, warm = 5760, onset = 8640, frames = 7680,
                   fade = 960, end = onset + frames, post = end + 1440,
                   total = post + 2400;
constexpr unsigned limit = 1u
                           << 20; // stop at -18 dBFS peak on the 24-bit input
constexpr int32_t sine[] = {
    0,      4277,   8481,   12539,  16383,  19947,  23170,  25996,
    28377,  30273,  31650,  32487,  32767,  32487,  31650,  30273,
    28377,  25996,  23170,  19947,  16383,  12539,  8481,   4277,
    0,      -4277,  -8481,  -12539, -16383, -19947, -23170, -25996,
    -28377, -30273, -31650, -32487, -32767, -32487, -31650, -30273,
    -28377, -25996, -23170, -19947, -16383, -12539, -8481,  -4277};
constexpr int32_t sine1200[] = {
    0,      5126,   10126,  14876,  19260,  23170,  26509,  29196,
    31163,  32364,  32767,  32364,  31163,  29196,  26509,  23170,
    19260,  14876,  10126,  5126,   0,      -5126,  -10126, -14876,
    -19260, -23170, -26509, -29196, -31163, -32364, -32767, -32364,
    -31163, -29196, -26509, -23170, -19260, -14876, -10126, -5126};
constexpr int32_t peaks[] = {2107,  3340,  5293,  8389, 13295,
                             21071, 33396, 52929, 83886};
constexpr bool valid(unsigned db) {
  return db >= 40 && db <= 72 && db % 4 == 0;
}
constexpr int32_t peak(unsigned db) {
  return valid(db) ? peaks[(72 - db) / 4] : 0;
}
// One 1 kHz period and a 20 ms smoothstep on each end. No externally supplied
// PCM.
constexpr int32_t sample(unsigned n, unsigned db, bool shifted = false) {
  if (n >= frames || !valid(db))
    return 0;
  unsigned edge = n < frames - 1 - n ? n : frames - 1 - n;
  int32_t amplitude = shifted ? sine1200[n % 40] : sine[n % 48];
  int64_t value = int64_t(peak(db)) * amplitude / 32767;
  if (edge < fade)
    value = value * edge * edge * (3 * fade - 2 * edge) /
            (int64_t(fade) * fade * fade);
  return int32_t(value);
}
static_assert(total == 20160 && frames == 7680 && peak(40) <= 83887);
} // namespace r01
