#pragma once
#include "wire.hpp"

namespace r120 {
// Optional Charlie effect. Capture the left Aux sample of a real 250 ms
// hit, then read it backwards into both Aux outputs just before a downbeat.
// Address the OUTPUT by transmission time. Do not shift the beat by Hop.
class Reverse {
    static constexpr unsigned Length = Rate / 4;
    int16_t mono[Length]{};
    uint32_t first = 0, beat = 0, have = 0;

  public:
    void reset() { first = beat = have = 0; }
    bool arm(uint32_t frame, uint32_t downbeat) {
        reset();
        if (downbeat < frame || downbeat - frame < 2 * Length + Hop * Frames)
            return false;
        first = frame;
        beat = downbeat;
        return true;
    }
    void capture(const Input &a, uint32_t k) {
        if (!beat || have == Length || (k + 1) * Frames <= first)
            return;
        Stereo src;
        if (!a.raw() || a.raw()->writer() != Role::A || a.number() != k || !a.read(Aux, src) ||
            k * Frames > first + have)
            return reset();
        for (unsigned j = 0; j < Frames && have < Length; ++j)
            if (k * Frames + j == first + have)
                mono[have++] = src.pcm[2 * j];
    }
    bool emit(Wire &c) const {
        if (have != Length || c.writer() != Role::C)
            return false;
        const unsigned start = c.number() * Frames;
        if (start >= beat || start + Frames <= beat - Length)
            return false;
        Stereo out{};
        for (unsigned j = 0; j < Frames; ++j) {
            unsigned i = beat - 1 - (start + j);
            if (i < Length)
                out.pcm[2 * j] = out.pcm[2 * j + 1] = mono[i];
        }
        return c.put(Aux, out);
    }
};
static_assert(sizeof(Reverse) == 24012);
} // namespace r120
