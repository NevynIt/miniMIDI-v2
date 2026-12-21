#pragma once
#include <cstdint>

// Build the next map off the audio path. Index 0 is the clock owner.
// The caller supplies counts in turn order and keeps the logical track IDs.
namespace pcm16 {
struct Frame {
    uint16_t start[16]{}; // bit offset of first PCM16 sample, 0 if listening
    uint16_t spareStart = 0, spareBits = 0;
    uint8_t changes = 0, channels = 0;
};

constexpr bool allocate(Frame &result, const uint8_t *counts, unsigned boards, unsigned gap,
                        unsigned earliestFollower = 0) {
    if (!counts || !boards || boards > 16 || gap > 16)
        return false;
    Frame next{};
    unsigned at = 16; // A's number
    for (unsigned i = 0; i < boards; ++i) {
        if (!counts[i])
            continue;
        if (i) {
            at += gap;
            if (at < earliestFollower)
                return false;
            ++next.changes;
        }
        next.start[i] = at;
        at += 16 * counts[i];
        if (at > 256)
            return false;
        next.channels += counts[i];
    }
    const unsigned wrap = next.changes ? gap : 0;
    if (at + wrap > 256)
        return false;
    if (next.changes)
        ++next.changes;
    next.spareStart = at;
    next.spareBits = 256 - at - wrap;
    result = next;
    return true;
}
} // namespace pcm16
