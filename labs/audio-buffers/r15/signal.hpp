#pragma once
#include "tape.hpp"

namespace tape {
// Fully generated data. The test marker at frame zero is asymmetric. The
// underlying triangle pilots keep the two channels distinguishable in rests.
struct Source {
    mm::Synth synth{};
    static int triangle(int p) { return p < 120 ? 2 * p : p < 360 ? 480 - 2 * p : 2 * p - 960; }
    void render(Audio &live, Word tick, Word length, bool echo) {
        Word turn = tick / length;
        if (echo && turn) {
            live = {};
            return;
        }
        Word phase = tick % length;
        Word start = phase * Frames % (mm::Slots * mm::Frames);
        if (!start)
            synth = {};
        int gain = (echo ? 1 : 2 + int(turn)) + int(phase % 13);
        for (Word i = 0; i < Frames; ++i) {
            if (!(i % mm::Frames))
                synth.apply((start + i) / mm::Frames, mm::schedule((start + i) / mm::Frames));
            const int v = synth.next();
            live.samples[i] = {mm::pcm(v + gain * triangle(i)),
                               mm::pcm(-v / 2 + (gain + 1) * triangle((3 * i) % Frames))};
        }
        if (!phase && echo)
            live.samples[0] = {12000, -8000};
        if (!echo && phase == 1)
            live.samples[9] = {30000, -28000}; // hot overdub exercises both rails
    }
};

} // namespace tape
