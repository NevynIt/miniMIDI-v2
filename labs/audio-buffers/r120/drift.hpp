#pragma once
#include "wire.hpp"

namespace r120 {
// Optional endpoint adapter. Both calls run on the SAME owner, outside IRQ.
// Each unit is an interleaved stereo frame. No heap, resampling or edits to
// musical block numbers. A USB implementation must support variable packets
// (capture) or honor a rate request (playback) to close this control loop.
struct Elastic {
    static constexpr unsigned Capacity = 384, Target = Capacity / 2, Margin = 32;
    int16_t pcm[2 * Capacity]{};
    unsigned at = 0, size = 0, high = 0, low = Capacity;
    unsigned under = 0, over = 0;
    void flush() { at = size = 0; }
    bool write(const int16_t *src, unsigned n) {
        if (n > Capacity - size) {
            ++over;
            return false;
        }
        for (unsigned j = 0; j < n; ++j) {
            unsigned dst = 2 * ((at + size + j) % Capacity);
            pcm[dst] = src[2 * j];
            pcm[dst + 1] = src[2 * j + 1];
        }
        size += n;
        if (size > high)
            high = size;
        return true;
    }
    bool read(int16_t *dst, unsigned n) {
        if (n > size) {
            ++under;
            std::memset(dst, 0, sizeof(int16_t) * 2 * n);
            return false;
        }
        for (unsigned j = 0; j < n; ++j) {
            dst[2 * j] = pcm[2 * at];
            dst[2 * j + 1] = pcm[2 * at + 1];
            at = (at + 1) % Capacity;
        }
        size -= n;
        if (size < low)
            low = size;
        return true;
    }
    // Before each USB transaction. High capture fill needs a larger packet.
    // High playback fill needs a smaller delivery. ±1 changes the packet
    // boundary, never the number of frames emitted on TDM.
    unsigned packet(bool capture) const {
        const int center = int(Target) + (capture ? int(Frames) / 2 : -int(Frames) / 2);
        const int error = int(size) - center;
        const int delta = error > int(Margin) ? 1 : error < -int(Margin) ? -1 : 0;
        return unsigned(int(Frames) + (capture ? delta : -delta));
    }
};
} // namespace r120
