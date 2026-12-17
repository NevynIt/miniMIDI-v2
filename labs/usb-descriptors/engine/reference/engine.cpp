// A small signal-path test. Replace this file to bring your own engine.
#include "engine.hpp"
namespace engine {
namespace {
uint32_t phase;
uint8_t port, status, key, velocity, gain;
} // namespace
bool init() {
    return true;
}
void reset() {
    phase = port = status = key = velocity = 0;
    gain = 127;
}
bool process(Input in, Output out, Events midi) {
    for (auto m : midi) {
        const auto channel = m.status & 15;
        if (m.cin == 11 && m.data1 == 7)
            gain = m.data2;
        if (m.cin == 9 && m.data2) {
            port = m.port;
            status = channel;
            key = m.data1;
            velocity = m.data2;
        } else if (m.port == port && channel == status &&
                   (((m.cin == 8 || m.cin == 9) && m.data1 == key) ||
                    (m.cin == 11 && (m.data1 == 120 || m.data1 == 123)))) {
            velocity = 0;
        }
    }
    for (int i = 0; i < frames; ++i) {
        out[i] = in[i];
        out[i].sample[0] = in[i].sample[0] * gain / 127;
        // Test tone identifies the source port, 330 Hz on port 1 through 880 Hz on port 6.
        phase = (phase + (port + 2) * 110) % rate;
        out[i].sample[1] = (phase < rate / 2 ? 32 : -32) * velocity;
    }
    return true;
}
} // namespace engine
