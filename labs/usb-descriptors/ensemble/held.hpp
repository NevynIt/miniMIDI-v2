#pragma once
#include "band.hpp"

namespace band {
// Keep USB MIDI and the control session separate. DTR loss must release
// editor keys without cancelling other controllers or the score.
struct Held {
    uint32_t keys[2][16][4]{};
    void input(engine::Midi m) {
        if (m.port < 1 || m.port > 2 || m.data1 > 127 || m.data2 > 127 || m.cin != (m.status >> 4))
            return;
        auto& bits = keys[m.port - 1][m.status & 15][m.data1 >> 5];
        if (m.cin == 9 && m.data2)
            bits |= 1u << (m.data1 & 31);
        else if (m.cin == 8 || m.cin == 9)
            bits &= ~(1u << (m.data1 & 31));
        band::input(m);
    }
    void release(bool active) {
        for (unsigned port = 0; port < 2; port++)
            for (unsigned ch = 0; ch < 16; ch++)
                for (unsigned k = 0; k < 4; k++) {
                    auto& bits = keys[port][ch][k];
                    while (bits) {
                        auto pitch = uint8_t(32 * k + __builtin_ctz(bits));
                        bits &= bits - 1;
                        if (active)
                            band::input({uint8_t(port + 1), 8, uint8_t(128 + ch), pitch, 0});
                    }
                }
    }
};
} // namespace band
