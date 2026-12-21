#include "deck.hpp"
#include <emscripten/emscripten.h>

using namespace r76;
namespace {
Deck deck;
unsigned state[20];
} // namespace
#define API extern "C" EMSCRIPTEN_KEEPALIVE
API int boot(unsigned media, unsigned wet) {
    deck.reset();
    deck.send(Ember, wet);
    return deck.mount(media);
}
API void send(unsigned status, unsigned a, unsigned b, unsigned source) {
    deck.send(status, a, b, source);
}
API int16_t *render() {
    deck.tick();
    return deck.player.left;
}
API int16_t *right() {
    return deck.player.right;
}
API unsigned *inspect() {
    const auto &m = deck.meter;
    const auto &s = deck.player.stats;
    unsigned values[] = {deck.selection,      deck.ready,        deck.voices(Soft),
                         deck.voices(Reed),   deck.voices(Halo), deck.voices(Pocket),
                         deck.down,           m.preload,         m.bytes,
                         m.combined,          s.steals,          m.cuts,
                         m.fallbacks,         m.errors,          s.starved,
                         s.clipped + m.clips, m.attacks,         deck.media,
                         m.maxBurst,          m.verified};
    static_assert(sizeof values == sizeof state);
    memcpy(state, values, sizeof values);
    return state;
}
