#include "concert.hpp"
#include "tail.hpp"
#include <emscripten/emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
using namespace r119;
namespace {
Concert band;
Take raw;
unsigned cacheKey = UINT32_MAX;
int16_t audio[Count][samples];
Hit hit;
} // namespace
// Render packets through the actual workers on a room or fault change.
// Faders, solo and scrubbing reuse this take with the R117 integer gains.
API int16_t *remix(unsigned room, unsigned voice, unsigned wet, unsigned gap, unsigned mute, unsigned input) {
    if (room > 1 || voice > 127 || wet > 127 || (gap & ~6u) || (mute & ~7u) || input > 1)
        return nullptr;
    const unsigned key = room | gap | (input << 3);
    if (cacheKey != key) {
        cacheKey = UINT32_MAX;
        if (!raw.render(band, settings(room, 127, 127), gap, 0, input))
            return nullptr;
        cacheKey = key;
    }
    for (unsigned n = 0; n < samples; n++) {
        const int a = mute & r117::A ? 0 : raw.pcm[Dry][n];
        const int b = mute & r117::B ? 0 : r117::gain(raw.pcm[Octave][n], voice);
        const int c = mute & r117::C ? 0 : r117::gain(raw.pcm[Echo][n], wet);
        audio[Dry][n] = int16_t(a);
        audio[Octave][n] = int16_t(b);
        audio[Echo][n] = int16_t(c);
        if (a + b + c > 32767 || a + b + c < -32768)
            return nullptr;
        audio[Main][n] = int16_t(a + b + c);
    }
    return audio[0];
}
API int16_t *correction(unsigned id, unsigned velocity, unsigned tune) {
    return hit.render(id, velocity, tune) ? hit.mono[0] : nullptr;
}
