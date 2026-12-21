#pragma once
#define DSP_CORE_ONLY 1
#define DSP_NATIVE_CHAIN 1
#define DSP_FIXED 1
#define DSP_PRECISION 16
#define DSP_PHASE_BITS 32
#include "dsp/midi.hpp"
#include "starter.hpp"

namespace starter {
inline Phase pitch(unsigned key) {
    static constexpr Phase table[] = {
#include "pitch.inc"
    };
    return table[key];
}
} // namespace starter

// Glass Tide's actual R08 track 0. Keep all note offsets within a USB frame.
// Three quiet samples pad the 786429-frame loop to a whole packet.
struct Player {
    struct Note {
        unsigned frame, key, velocity;
    };
    static constexpr Note score[] = {
#include "score.inc"
    };
    starter::Keys<starter::Compact, 3> keys;
    unsigned cursor{}, sample{};
    void reset() {
        keys.reset();
        cursor = sample = 0;
    }
    void render(int16_t* output) {
        dsp::Event events[2]{};
        unsigned n = 0;
        while (cursor < std::size(score) && score[cursor].frame < sample + 48) {
            auto a = score[cursor++];
            auto& e = events[n++];
            e.frame = a.frame - sample;
            e.type = a.velocity ? dsp::Event::On : dsp::Event::Off;
            e.a = a.key;
            e.b = a.velocity;
        }
        int mix[48];
        keys.render(mix, {events, n});
        for (int i = 0; i < 48; i++) {
            // Distinct channels make swaps visible in the return.
            output[i * 2] = int16_t(mix[i]);
            output[i * 2 + 1] = int16_t(mix[i] * 3 / 4);
        }
        sample += 48;
        if (sample == 786432)
            reset();
    }
};
