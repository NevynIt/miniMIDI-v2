#include "concert.hpp"
#include "tail.hpp"
#include <emscripten/emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
using namespace r119;
namespace {
Concert band;
Take raw[2];
bool prepared[2]{};
int16_t audio[Count][samples];
Hit hit;
} // namespace
// Two full transport rehearsals at unity return gains. Scrubbing, solo and
// dropout compare the very same take. The native test physically removes
// those RX blocks in the simulation. parity.mjs compares every sample.
API int16_t *remix(unsigned room, unsigned voice, unsigned wet, unsigned gap, unsigned mute) {
    if (room > 1 || voice > 127 || wet > 127 || (gap & ~6u) || (mute & ~7u))
        return nullptr;
    auto &t = raw[room];
    if (!prepared[room] && !t.render(band, settings(room, 127, 127)))
        return nullptr;
    prepared[room] = true;
    for (unsigned k = 0; k < blocks; k++) {
        const unsigned hide = mute | ((k >= gapStart && k < gapEnd) ? gap : 0);
        for (unsigned n = k * 96; n < (k + 1) * 96; n++) {
            const int a = hide & r117::A ? 0 : t.pcm[Dry][n];
            const int b = hide & r117::B ? 0 : r117::gain(t.pcm[Octave][n], voice);
            const int c = hide & r117::C ? 0 : r117::gain(t.pcm[Echo][n], wet);
            audio[Dry][n] = int16_t(a);
            audio[Octave][n] = int16_t(b);
            audio[Echo][n] = int16_t(c);
            if (a + b + c > 32767 || a + b + c < -32768)
                return nullptr;
            audio[Main][n] = int16_t(a + b + c);
        }
    }
    return audio[0];
}
API int16_t *correction(unsigned id, unsigned velocity, unsigned tune) {
    return hit.render(id, velocity, tune) ? hit.mono[0] : nullptr;
}
