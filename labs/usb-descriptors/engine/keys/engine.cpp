// Playable reference for the same engine interface as the external rack.
#include "engine.hpp"
#include "studio.hpp"
namespace engine {
namespace {
mm::Keys instrument;
mm::Effects effects;
} // namespace
bool init() {
    return true;
}
void reset() {
    instrument.reset();
    effects.reset();
}
bool process(Input in, Output out, Events midi) {
    for (auto event : midi) {
        if (event.cin == (event.status >> 4))
            instrument.midi(event.status, event.data1, event.data2, event.port);
    }
    int16_t mono[frames];
    instrument.render(mono);
    for (int i = 0; i < frames; ++i) {
        auto& lanes = out[i].sample;
        lanes[0] = lanes[1] = mono[i];
        if constexpr (channels == 4) {
            lanes[3] = in[i].sample[2];
            lanes[2] = effects.process(lanes[3], true, true);
        }
    }
    return true;
}
} // namespace engine
