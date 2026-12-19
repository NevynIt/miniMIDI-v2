// Adapt DSP-VM rack images and the Sequencer kit to Studio's 64-frame matrix.
#include <emscripten.h>
#include "dsp/rack.hpp"
#include "kit.hpp"
#include "mixer.hpp"
#include "space.hpp"

namespace {
#include "bank.hpp"
constexpr int frames = studio::matrix::frames;
struct Player {
    std::unique_ptr<dsp::Rack> rack;
    band::Kit kit;
    int program = -1;
    int count = 0;
    dsp::Event queue[dsp::Rack::MaxEvents];
    int16_t mono[frames];

    void clear() {
        if (rack) rack->reset();
        kit = {};
        count = 0;
    }

    void render() {
        if (rack) {
            if (!rack->begin(frames, nullptr, {queue, size_t(count)}) || !rack->run()) {
                clear();
                std::fill_n(mono, frames, 0);
                return;
            }
            for (int i = 0; i < frames; ++i)
                mono[i] = studio::matrix::pcm(int(rack->output(0, i) * 32768));
        } else {
            for (int i = 0, j = 0; i < frames; ++i) {
                while (j < count && queue[j].frame == i) {
                    auto &event = queue[j++];
                    if (event.type == dsp::Event::On) kit.hit(event.a, event.b);
                }
                mono[i] = kit.sample();
            }
        }
        count = 0;
    }
} players[5];
dsp::Space effects[2];
int16_t left[frames], right[frames];
float samples[2 * frames];
uint16_t peaks[9];
uint8_t routes[7];
uint32_t strips[7];
void wet(unsigned bus, int16_t *data) {
    for (int i = 0; i < frames; ++i) data[i] = effects[bus].process(data[i]);
}
}

#define API extern "C" EMSCRIPTEN_KEEPALIVE
API int program(unsigned slot, int kind) {
    if (slot >= 5 || kind < -1 || kind > int(std::size(bank))) return 0;
    auto &p = players[slot];
    p.clear();
    p.rack.reset();
    p.program = kind;
    if (kind >= 0 && kind < int(std::size(bank))) {
        p.rack = std::make_unique<dsp::Rack>();
        if (!p.rack->loadPackage(bank[kind])) return 0;
    }
    return 1;
}
API void strip(unsigned row, unsigned mask, unsigned value, unsigned mode) {
    if (row >= 7) return;
    routes[row] = mask;
    strips[row] = value;
    if (row >= 5) effects[row - 5].select(mode);
}
API void silence() {
    for (auto &p : players) p.clear();
    for (auto &fx : effects) fx.select(0);
}
API int midi(unsigned slot, int offset, int source, int status, int a, int b, int inlet) {
    if (slot >= 5) return 0;
    auto &p = players[slot];
    if (p.program < 0) return 0;
    // An internal MIDI processor addresses its own ports by inlet number.
    const bool routed = p.rack && p.rack->instruments[0].routed;
    if (!status && routed) { p.clear(); return 1; }
    if (p.count == dsp::Rack::MaxEvents) p.clear();
    auto type = !status ? dsp::Event::Disconnect : (status & 240) == 176 ? dsp::Event::CC :
                (status & 240) == 144 && b ? dsp::Event::On : dsp::Event::Off;
    p.queue[p.count++] = {offset, type, routed ? (inlet == 2 ? 2 : 1) : source, status ? (status & 15) + 1 : 0, a, b};
    return 0;
}
API const uint16_t *meters() { return peaks; }
API const float *render(unsigned master) {
    const int16_t *sources[5];
    for (int i = 0; i < 5; ++i) {
        players[i].render();
        sources[i] = players[i].mono;
    }
    studio::mixBlock(sources, left, right, routes, strips, master, peaks, wet);
    for (int i = 0; i < frames; ++i) {
        samples[i] = left[i] / 32768.f;
        samples[frames+i] = right[i] / 32768.f;
    }
    return samples;
}
