#include <minimidi/windows.hpp>
#include <cmath>

namespace {
using namespace minimidi;
constexpr int steps = 16, blocks = 180, frames = blocks * 32;
constexpr int length = steps * frames;
constexpr int melody[steps] = {220,0,330,0,440,0,0,392,294,0,330,0,196,0,247,0};
float taps[2][length];

// A short plucked tone with a soft attack and a silent end to each step.
void pluck(Pcm& out, int step, int offset, int octave) {
    const int hz = melody[step % steps] * octave;
    for (int i = 0; i < 32; ++i) {
        const int n = offset * 32 + i;
        const double phase = n * hz * (6.283185307179586 / 48000);
        const double tail = 1.0 - double(n) / frames;
        const double env = (n < 144 ? n / 144.0 : 1.0) * tail * tail;
        out.sample[i] = std::int16_t(7800 * env *
            (std::sin(phase) + 0.3 * std::sin(2 * phase)));
    }
}
}

// Return adjacent dry and delayed PCM planes. Rebuild only on control changes.
extern "C" float* render(int delaySteps, int edited) {
    if (delaySteps < 1 || delaySteps > 4) return nullptr;
    alignas(64) static Pcm storage[1024];
    Track<Pcm,1024,2> track;
    if (!track.prepare(storage)) return nullptr;
    const auto& direct = track;
    const auto& echo = track;
    // Prime the previous bar so the first echo already crosses the loop seam.
    for (int b = 0; b < 2 * steps * blocks; ++b) {
        if (!track.advance(b)) return nullptr;
        auto future = track.edit(2);
        if (!future) return nullptr;
        pluck(*future, (b+2)/blocks, (b+2)%blocks, 1);
        if (edited && b > 0) {
            auto history = track.edit(-1);
            if (!history) return nullptr;
            pluck(*history, (b-1)/blocks, (b-1)%blocks, 2);
        }
        if (b < steps * blocks) continue;
        auto dry = direct.read();
        auto wet = echo.read(-delaySteps * blocks);
        if (!dry || !wet) return nullptr;
        for (int i = 0; i < 32; ++i) {
            const int pos = b * 32 + i - length;
            taps[0][pos] = dry->sample[i] / 32768.f;
            taps[1][pos] = wet->sample[i] / 32768.f;
        }
    }
    return taps[0];
}
