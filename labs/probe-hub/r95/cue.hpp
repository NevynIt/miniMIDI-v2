#pragma once
#include <cmath>
#include <cstdint>
namespace cue {
constexpr unsigned frames = 480 * 60, words = frames * 2;
enum Mode { zero, phrase, floor, reference };
inline uint32_t sample(Mode m, unsigned i, const float *wave) {
    if (m == zero || m == floor || i < 4800 || i >= 26400)
        return 0;
    unsigned t = i - 4800, n = t / 7200, pos = t % 7200;
    unsigned freq[] = {33, 44, 55};       // 660, 880, 1100 Hz
    unsigned gain[] = {2107, 3340, 5293}; // -72, -68, -64 dBFS peak, signed 24-bit
    int f = freq[n], a = gain[n];
    if (m == reference) {
        if (i < 11520 || i >= 18720)
            return 0;
        f = 50;
        a = 5293;
        pos = i - 11520;
    }
    unsigned edge = pos < 3600 ? pos : 7199 - pos;
    float env = edge < 960 ? edge / 960.f : 1.f;
    return uint32_t(int32_t(wave[(pos * f) % 2400] * a * env)) << 8;
}
inline void table(float *wave) {
    for (unsigned i = 0; i < 2400; i++)
        wave[i] = sinf(i * (6.28318530718f / 2400));
}
} // namespace cue
