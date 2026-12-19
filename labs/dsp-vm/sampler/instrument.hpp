#pragma once
#include "player.hpp"
#include "../studio/fx.hpp"
namespace studio {
struct FxImage {
    static Fx ember() {
        struct Frozen : Fx {
            Frozen() {
#include "ember.inc"
            }
        };
        return Frozen{};
    }
};
} // namespace studio
namespace samples {
struct Instrument : Player {
    studio::Fx fx[2]{studio::FxImage::ember(), studio::FxImage::ember()};
    bool wet = false;
    int16_t left[Block], right[Block];
    void tick() {
        render(left, right);
        if (wet) {
            fx[0].process(left);
            fx[1].process(right);
        }
    }
    void midi(unsigned status, unsigned a, unsigned b) {
        if (a > 127 || b > 127)
            return;
        switch (status & 240) {
        case 128:
            off(a);
            break;
        case 144:
            note(a, b);
            break;
        case 176:
            if (a == 64)
                sustain(b >= 64);
            else if (a == 120 || a == 123) {
                silence();
                for (auto &f : fx)
                    f.reset();
            } else
                for (auto &f : fx)
                    f.cc(a, b);
            break;
        case 192:
            if (index.head)
                for (unsigned i = 0; i < index.head->programs; i++)
                    if (index.programs[i].program == a && index.programs[i].bank == preset->bank) {
                        select(i);
                        break;
                    }
        }
    }
};
} // namespace samples
