#pragma once
#include <cstdint>

// Fixed16 stereo matrix for Studio. One invocation on the audio core per
// 64-frame block. All memory belongs to this call or to the caller.
namespace studio {
namespace matrix {
constexpr unsigned frames = 64;

// Gain in Q12. The reciprocal is exact after rounding for 0..127.
// 7 * 32768 * (1.27 squared in Q12) fits a signed 32-bit accumulator.
constexpr unsigned gain(unsigned level) { return (level * 41943u + 512u) >> 10; }
static_assert(gain(100) == 4096 && gain(50) == 2048);
static_assert(7u * 32768u * 6610u + 2048u < 0x7fffffffu);

constexpr unsigned panGain(unsigned level, unsigned pan, unsigned side) {
    if (side == 1 && pan < 64)
        return (level * pan + 32) >> 6;
    if (side == 0 && pan > 64)
        // 4161 / 2^18 approximates 1/63, with full cut at 127.
        return (level * (127 - pan) * 4161u + 131072u) >> 18;
    return level;
}

inline int16_t pcm(int value) { return int16_t(value < -32768 ? -32768 : value > 32767 ? 32767 : value); }
inline unsigned magnitude(int value) { return unsigned(value < 0 ? -value : value); }
} // namespace matrix

// Rows 0..4 are playback L/R, instruments A/B and kit. Rows 5 and 6
// are X and Y returns. The caller supplies distinct input/output blocks.
// process(bus,mono) renders only the wet bus, including its effect level.
// A muted strip silences its sends too. Pan leaves the mono sends intact.
inline void mixBlock(const int16_t *const sources[5], int16_t *left, int16_t *right, const uint8_t routes[7],
                     const uint32_t strips[7], unsigned master, uint16_t peaks[9],
                     void (*process)(unsigned, int16_t *),unsigned meter = 9) {
    using namespace matrix;
    int16_t wet[2][frames];
    const int16_t *rows[] = {sources[0], sources[1], sources[2], sources[3], sources[4], wet[0], wet[1]};
    int16_t *outputs[] = {wet[0], wet[1], left, right};
    unsigned levels[7];
    const unsigned volume = gain(master & 127);
    for (unsigned r = 0; r < 7; ++r)
        levels[r] = (strips[r] & 0x10000u) ? 0u : gain(strips[r] & 127);

    // One wide accumulator reused for X, Y, L and R, in that order.
    // The row bound excludes all backward edges, even for an invalid mask.
    for (unsigned pass = 0; pass < 4; ++pass) {
        const unsigned bit = 1u << (pass ^ 2u);
        int32_t sum[frames]{};
        const unsigned count = pass < 2 ? 5 + pass : 7;
        for (unsigned r = 0; r < count; ++r) {
            if (!(routes[r] & bit) || !levels[r])
                continue;
            unsigned scale = levels[r];
            if (pass >= 2) {
                scale = (scale * volume + 2048u) >> 12;
                scale = panGain(scale, (strips[r] >> 8) & 127u, pass - 2);
            }
            const auto *src = rows[r];
            for (unsigned i = 0; i < frames; ++i)
                sum[i] += int(src[i]) * int(scale);
        }
        auto *dst = outputs[pass];
        for (unsigned i = 0; i < frames; ++i)
            dst[i] = pcm((sum[i] + 2048) >> 12);
        // Keep processing disconnected sends so that tails ring out.
        if (pass < 2 && process)
            process(pass, dst);
    }

    // Post-fader peaks stay useful even when a row has no cables. Meters
    // show the source before pan, and the actual L/R samples after master.
    if (peaks) for (unsigned r = meter < 9 ? meter : 0; r < (meter < 9 ? meter+1 : 9); ++r) {
        const auto *src = r < 7 ? rows[r] : outputs[r - 5];
        unsigned peak = 0;
        for (unsigned i = 0; i < frames; ++i) {
            unsigned sample = magnitude(src[i]);
            if (peak < sample)
                peak = sample;
        }
        if (r < 7)
            peak = (peak * levels[r] + 2048) >> 12;
        peaks[r] = uint16_t(peak > 32768 ? 32768 : peak);
    }
}
} // namespace studio
