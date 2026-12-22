// Separate R98 experiment. One drum hit, no echo or other effects. Charlie
// has ROM versions of both banks and receives a trigger, not long PCM from A.
#pragma once
#include "workers.hpp"
#include "player.hpp"
namespace r119 {
class Correction {
    r99::Player small{}, large{};
    unsigned tuning = 0;

  public:
    static constexpr Role role = Role::C;
    void reset() {
        small.panic();
        large.panic();
    }
    void bind(const mmb1::Bank &flash, const mmb1::Bank &stage, unsigned tune) {
        reset();
        small.bind(nullptr, &flash);
        large.bind(&stage);
        tuning = tune;
    }
    bool process48(const Work &x, Stereo &out) {
        out = {};
        if (!x.input || !x.events || x.notes.loss || x.notes.count > 1) {
            reset();
            return false;
        }
        for (unsigned i = 0; i < Frames; i++) {
            if (x.notes.count && i == x.notes.events[0].offset) {
                const auto &e = x.notes.events[0];
                if (e.status != 0x99 || e.a < 36 || e.a > 43 || !e.b ||
                    !small.strike({e.source, e.session}, 0, e.a - 36, e.a, e.b, tuning) ||
                    !large.strike({e.source, e.session}, 0, e.a - 36, e.a, e.b, tuning)) {
                    reset();
                    return false;
                }
            }
            int shortPCM[8]{}, longPCM[8]{};
            small.mix(shortPCM);
            large.mix(longPCM);
            const int d = longPCM[0] - shortPCM[0];
            if (d < -32768 || d > 32767) {
                reset();
                return false;
            }
            out.pcm[i * 2] = out.pcm[i * 2 + 1] = int16_t(d);
        }
        return true;
    }
};
} // namespace r119
