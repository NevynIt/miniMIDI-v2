// Fixed16 Duet rack. One shared USB send, independently reset on mode changes.
// The 12 kHz wet path trades bandwidth for delay time. Keep dry audio at 48 kHz.
#pragma once
#include "dsp/numeric.hpp"
namespace dsp {
struct Space {
    Sample ring[1920]{};
    unsigned cursor[4]{}, phase{};
    int sum{}, last{}, next{};
    unsigned mode{};
    void select(unsigned m) {
        if (m != mode) {
            *this = {};
            mode = m;
        }
    }
    int tick(int x, int feedback = 80) {
        auto& i = cursor[0];
        if (mode == 1) {
            int y = ring[i];
            ring[i] = saturate(x + y * feedback / 128);
            if (++i == 1920)
                i = 0;
            return y;
        }
        // Orthogonal feedback delay network. Four mutually prime delays.
        constexpr unsigned lengths[] = {337, 421, 503, 641};
        Sample* taps[4];
        int total = 0;
        unsigned base = 0;
        for (int k = 0; k < 4; ++k) {
            taps[k] = &ring[base + cursor[k]];
            total += *taps[k];
            if (++cursor[k] == lengths[k])
                cursor[k] = 0;
            base += lengths[k];
        }
        int y = *taps[0] - *taps[1] + *taps[2] - *taps[3];
        for (auto tap : taps)
            *tap = saturate(x / 2 + (*tap - total / 2) * 7 / 8);
        return y / 2;
    }
    Sample process(Sample x, int feedback = 80) {
        if (!mode)
            return 0;
        if (mode == 3)
            return saturate(int(x) * 4);
        sum += x;
        if (++phase == 4) {
            phase = 0;
            last = next;
            next = tick(sum / 4, feedback);
            sum = 0;
        }
        return Sample(last + ((next - last) * int(phase) >> 2));
    }
};
inline Space space;
} // namespace dsp
