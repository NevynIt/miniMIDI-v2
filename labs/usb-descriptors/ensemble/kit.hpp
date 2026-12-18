#pragma once
#include <cstdint>
// Four short fixed-point percussion voices. No samples or heap allocation.
namespace band {
struct Kit {
    struct Voice {
        unsigned phase, level;
    };
    Voice voices[4]{};
    uint32_t noise = 1;
    void hit(int key, unsigned velocity) {
        unsigned i = key < 38 ? 0 : key < 42 ? 1 : key < 48 ? 2 : 3;
        voices[i] = {0, velocity * 100};
    }
    int sample() {
        int result = 0;
        for (unsigned i = 0; i < 4; i++) {
            auto& v = voices[i];
            if (!v.level)
                continue;
            v.level -= 1 + (v.level >> (i == 2 ? 9 : 11));
            int wave;
            if (i == 1 || i == 2) {
                noise ^= noise << 13;
                noise ^= noise >> 17;
                noise ^= noise << 5;
                wave = int(noise >> 24) - 128;
                if (i == 2)
                    wave /= 2;
            } else {
                v.phase += (i ? 214 : 66) + (v.level >> 5);
                int ramp = int((v.phase >> 7) & 511) - 256;
                wave = (ramp < 0 ? -ramp : ramp) - 128;
            }
            result += wave * int(v.level) >> 7;
        }
        return result;
    }
};
} // namespace band
