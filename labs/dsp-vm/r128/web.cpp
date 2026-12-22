#include "scene.hpp"
#include <emscripten/emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
using namespace r128;
namespace {
Scene scene;
Peer peer;
Depth choice = preset(Both);
int16_t audio[20 * 96];
uint16_t trace[20][3];
uint32_t elapsed;
unsigned held, attacks;
bool kit = true, hidden = true;
int original = 0;
unsigned previous[16]{};
} // namespace
// An isolated, two-second reference bar is the simulated Delta input.
// Never send the analysis buffer to the monitor. Listeners can change
// depths on the same pair while the real chord is held.
API int init() {
    if (!scene.open(true))
        return 0;
    scene.m.song.strip[2].mute = true;
    for (unsigned i = 0; i < 2000; i++) {
        scene.play(audio, 48, false);
        peer.push(audio);
    }
    scene.m.quiet();
    return peer.complete;
}
API unsigned write_depth(int low, int high) {
    auto &c = scene.m.colour;
    c.write(low, high);
    choice = c.target;
    return choice.kick * 256u + choice.hat;
}
API unsigned panel(unsigned mode, unsigned velocity) {
    auto &c = scene.m.colour;
    if (mode < 4)
        c.pad(Mode(mode), int(velocity));
    return write_depth(c.target.kick, c.target.hat);
}
API unsigned delta() {
    return peer.complete ? write_depth(peer.result.kick, peer.result.hat) : choice.kick * 256u + choice.hat;
}
API int start_take(int score) {
    original = score;
    if (!scene.open(true, original == 1))
        return 0;
    scene.m.colour.write(choice);
    elapsed = held = attacks = 0;
    for (auto &k : previous)
        k = 0;
    return 1;
}
API void route(int beat, int mute) {
    kit = beat;
    hidden = mute;
}
API void drum(unsigned index, int velocity) {
    if (index < 2 && velocity > 0)
        scene.note(0, index ? 38 : 36, bound(velocity));
}
API void panic() {
    scene.m.quiet();
    held = attacks = elapsed = 0;
}
API unsigned count(unsigned index) {
    switch (index) {
    case 0:
        return held;
    case 1:
        return attacks;
    case 2:
        return scene.m.drops;
    default:
        return elapsed;
    }
}
API uint16_t *scope() { return &trace[0][0]; }
API int16_t *process() {
    auto &m = scene.m;
    m.song.strip[0].mute = hidden;
    for (unsigned i = 0; i < 20; i++) {
        int16_t *out = audio + 96 * i;
        // Score 1 is the untouched R99 event list. Score 2 verifies the
        // four-second held take. Live mode holds one chord indefinitely.
        if (original)
            scene.play(out, 48, original == 1);
        else {
            if (!elapsed)
                scene.chord(true, 28);
            if (kit && elapsed % 250 == 0)
                scene.hit(elapsed / 250);
            m.render(out, 48);
        }
        ++elapsed;
        held = 0;
        for (unsigned j = 0; j < 16; j++) {
            auto &v = m.voice[j];
            if (v.tr == 2 && v.held) {
                ++held;
                if (v.strike > previous[j])
                    ++attacks;
            }
            previous[j] = v.tr == 2 ? v.strike : 0;
        }
        auto &c = m.colour;
        trace[i][0] = c.kWet;
        trace[i][1] = c.hWet;
        trace[i][2] = c.edge;
    }
    return audio;
}
