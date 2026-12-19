#include "instrument.hpp"
#include <emscripten/emscripten.h>
using namespace samples;
static Instrument player;
alignas(4) static uint8_t bytes[1024 * 1024], staging[PageBytes];
#define API extern "C" EMSCRIPTEN_KEEPALIVE
API uint8_t *image() { return bytes; }
API uint8_t *scratch() { return staging; }
API int load(unsigned n, unsigned program, unsigned voices, bool whole) {
    player.limit = std::clamp(voices, 1u, MaxVoices);
    player.whole = whole;
    for (auto &fx : player.fx)
        fx = studio::FxImage::ember();
    return n <= sizeof(bytes) && player.load(bytes, n, program);
}
API void send(unsigned status, unsigned a, unsigned b) { player.midi(status, a, b); }
API const Request *need() { return player.request() ? &player.cache.request : nullptr; }
API bool supply(unsigned n) { return player.cache.supply(staging, n); }
API const int16_t *render(bool wet) {
    player.wet = wet;
    player.tick();
    return player.left;
}
API const int16_t *right() { return player.right; }
API const Counts *counts() { return &player.stats; }
API unsigned active() { return player.active(); }
API unsigned region() { return player.lastRegion; }
API int selectProgram(unsigned i) { return player.select(i); }
API void budget(unsigned kbps) { player.streamKBps = kbps; }
