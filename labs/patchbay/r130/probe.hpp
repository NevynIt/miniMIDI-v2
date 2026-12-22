// R123 private acceptance check. No hardware initialisation or I/O.
// Arm the fixed preset first. Use source-relative blocks, zero-based.
#pragma once
#include "reflections.hpp"

namespace r130::probe {
constexpr unsigned blocks = 502; // Includes the last cross tap at 24047 and one quiet block.
constexpr int16_t input(int frame) {
    // Impulses at both sides of the block boundary and alternating signs.
    return frame == 47 ? 8191 : frame == 48 ? -8191 : frame == 6047 ? -3001 : frame == 12047 ? 4003 : 0;
}
inline Stereo source(unsigned n) {
    Stereo x{};
    if (n < blocks)
        for (unsigned i = 0; i < Frames; ++i)
            x.pcm[2 * i] = x.pcm[2 * i + 1] = input(int(n * Frames + i));
    return x;
}
inline bool check(unsigned n, bool bypass, Status status, const Print &p, const Stereo &main) {
    if (status != Status::Ready || n >= blocks)
        return false;
    for (unsigned i = 0; i < Frames; ++i) {
        const int at = int(n * Frames + i);
        const int dry = input(at);
        const int wet = bypass ? 0 : input(at - 6000) / 2 + input(at - 12000) / 4;
        if (p.pair.pcm[2 * i] != dry || p.pair.pcm[2 * i + 1] != dry + wet || p.solo[i] != wet ||
            main.pcm[2 * i] != dry || main.pcm[2 * i + 1] != dry)
            return false;
    }
    return true;
}
} // namespace r130::probe
