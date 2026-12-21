#pragma once
#include "ownership.hpp"

namespace r48 {
#include "tone.inc"
constexpr unsigned Capacity = 8;
using Owners = Receiver<Capacity>;

// Gentle B6 reference sound. Attack and release take at most 32 samples.
// This is a separate observation tap, never summed into the retained R37 lane.
struct Piano {
    struct Oscillator {
        uint32_t phase, step;
        int gain, target;
    };
    Oscillator osc[Capacity]{};
    void on(unsigned i, unsigned key, unsigned velocity) {
        osc[i] = {0, increments[key], 0, int(velocity) * 16};
    }
    void off(unsigned i) { osc[i].target = 0; }
    void kill(unsigned i) { osc[i] = {}; }
    void silence() { for (auto &v : osc) v = {}; }
    int16_t next() {
        int sum = 0;
        for (auto &v : osc) {
            if (!v.target && !v.gain) continue;
            if (v.gain < v.target) v.gain = v.target - v.gain < 64 ? v.target : v.gain + 64;
            if (v.gain > v.target) v.gain = v.gain - v.target < 64 ? v.target : v.gain - 64;
            v.phase += v.step;
            sum += int(sine[v.phase >> 24]) * v.gain / 32768;
        }
        static_assert(Capacity * 127 * 16 < 32768);
        return int16_t(sum);
    }
};
} // namespace r48
