#pragma once
#include "part.hpp"
#include <algorithm>
namespace r17 {
enum Command { Idle, Start, StageWire, StageMist, Switch, Stop, Foreign, BadABI };
struct Instrument {
    Voice voice[6]{};
    Gate gate[6]{};
    unsigned serial = 0, next = 0, colour = 52, ready = 2;
    bool enabled() const { return bank.active < 2; }
    void reset() {
        *this = {};
        bank.clear();
    }
    Error command(unsigned op) {
        if (op == Stop) {
            reset();
            return Ok;
        }
        if (op == Start) {
            if (enabled())
                return Occupied;
            auto e = bank.stage(Glass, 0);
            if (e != Ok)
                return e;
            bank.dial = 96;
            return bank.select(0);
        }
        if (!enabled())
            return EmptySlot;
        unsigned to = 1 - bank.active;
        if (op == Switch) {
            if (ready != to)
                return EmptySlot;
            ready = bank.active;
            return bank.select(to);
        }
        unsigned file = op == StageWire   ? WireFM
                        : op == StageMist ? Mist
                        : op == Foreign   ? M0
                        : op == BadABI    ? Hard
                                          : Empty;
        auto e = bank.stage(file, to);
        if (e == Ok)
            ready = to;
        return e;
    }
    void midi(unsigned status, unsigned key, unsigned value) {
        if (status == 11) {
            if (key == 74)
                colour = value;
            if (key == 71)
                bank.dial = value;
            return;
        }
        if (key < 48 || key > 84)
            return;
        if (status == 9 && value) {
            unsigned i = next;
            for (unsigned k = 0; k < 6; k++) {
                auto p = (next + k) % 6;
                if (!gate[p].down() && !voice[p].env) {
                    i = p;
                    break;
                }
            }
            next = (i + 1) % 6;
            serial = serial % 32767 + 1;
            gate[i] = {uint16_t(serial), uint8_t(key), uint8_t(value)};
        } else if (status == 8 || status == 9) {
            for (auto &g : gate)
                if (g.down() && g.key == key)
                    g.tag |= 0x8000;
        }
    }
    void block(int32_t *sum) {
        std::fill_n(sum, 32, 0);
        if (enabled())
            for (unsigned i = 0; i < 6; i++)
                voice[i].play(gate[i], colour, sum);
    }
};
} // namespace r17
