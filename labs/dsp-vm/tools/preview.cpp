// Browser-only reference renders from the same score and kernels as the trials.
#include "../spread/spread.hpp"
#include "../r35/phrase.hpp"
#include <emscripten/emscripten.h>

namespace {
int16_t audio[spread::Slots * spread::Frames];
}

extern "C" EMSCRIPTEN_KEEPALIVE const int16_t *score(unsigned count, unsigned parts) {
    using namespace spread;
    if (!count || count > Voices || parts > 16 || (parts && count != 36))
        return nullptr;
    Score score{};
    score.routes.width = (count + 2) / 3;
    Bank bank{};
    for (unsigned k = 0; k < Slots; ++k) {
        int32_t sum[3][Frames]{};
        if (k >= Hop) {
            unsigned t = k - Hop;
            score.step(t);
            for (unsigned i = 0; i < count; ++i)
                bank.one(i, score.routes.slot[i], curve(t), sum[i % 3]);
        }
        for (unsigned f = 0; f < Frames; ++f) {
            int value = 0;
            // R70 fans out A, B and C in order, then repeats the same three parts.
            for (unsigned i = 0; i < (parts ? parts : 3); ++i)
                value += sum[i % 3][f];
            audio[k * Frames + f] = mm::pcm(value);
        }
    }
    return audio;
}

// R35 compares each loaded VM entry with its native reference over 160 blocks.
// The browser never jumps into the relocated Arm image.
extern "C" EMSCRIPTEN_KEEPALIVE const int16_t *phrase(unsigned index) {
    constexpr unsigned ids[] = {7, 4, 5, 6};
    if (index >= 4) return nullptr;
    auto fm = dsp::native(ids[index])->group;
    Phrase v;
    v.reset();
    for (unsigned k = 0; k < 160; ++k) {
        bool down = v.gate(k);
        for (unsigned j = 0; j < 32; ++j) {
            v.env = down ? std::min(2048u, v.env + 32) : v.env ? v.env - 1 : 0;
            audio[k * 32 + j] = mm::pcm((int(fm(0, v.op)) * int(v.env)) >> 11);
        }
    }
    return audio;
}
