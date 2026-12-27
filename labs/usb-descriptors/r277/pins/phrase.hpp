#pragma once
#include "../r96/host.hpp"

// A USB-MIDI 1.0 event is a cable/CIN byte followed by three MIDI bytes.
// R105 SHOW pads, nominal K8 and keyboard controls. See APC Live panel.hpp
// (hit, noteAt, panelPacket) and r101/player.hpp at 64061fdd9210.
namespace duet {
using namespace r96;
struct Hit {
    unsigned us;
    Packet p;
};
constexpr Hit bar[] = {
    {0, {0x19, 0x90, 16, 127}},       {35250, {0x18, 0x80, 16, 0}},    {80100, {0x0b, 0xb0, 64, 127}},
    {110350, {0x09, 0x90, 62, 99}},   {113600, {0x09, 0x90, 65, 88}},  {116850, {0x09, 0x90, 69, 88}},
    {300750, {0x08, 0x80, 62, 0}},    {303500, {0x08, 0x80, 65, 0}},   {306250, {0x08, 0x80, 69, 0}},
    {410400, {0x1b, 0xb0, 55, 76}},   {500500, {0x19, 0x90, 17, 127}}, {535750, {0x18, 0x80, 17, 0}},
    {790200, {0x0b, 0xb0, 64, 0}},    {851800, {0x1b, 0xb0, 55, 52}},  {1000750, {0x19, 0x90, 24, 127}},
    {1035600, {0x18, 0x80, 24, 0}},   {1150500, {0x09, 0x90, 74, 86}}, {1370250, {0x08, 0x80, 74, 0}},
    {1500250, {0x19, 0x90, 25, 127}}, {1535100, {0x18, 0x80, 25, 0}},  {1610500, {0x09, 0x90, 69, 80}},
    {1690800, {0x08, 0x80, 69, 0}},   {1750200, {0x09, 0x90, 65, 72}}, {1920900, {0x08, 0x80, 65, 0}},
};
constexpr unsigned beats = sizeof bar / sizeof *bar, period = 2000000, limit = beats * 16;
constexpr Packet hold[] = {{0x0b, 0xb0, 64, 127}, {9, 0x90, 62, 99}, {9, 0x90, 65, 88},
                           {9, 0x90, 69, 88},     {8, 0x80, 62, 0},  {0x19, 0x90, 16, 127}};
constexpr Packet ghost = {9, 0x90, 81, 77};
constexpr Packet badCable = {0x29, 0x90, 63, 96};
constexpr unsigned fnv = 2166136261u;
constexpr unsigned hash(unsigned v, const Packet &p) {
    for (auto x : p)
        v = (v ^ x) * 16777619u;
    return v;
}
constexpr Byte note(unsigned i) {
    return i < 40 ? (4 - i / 8) * 8 + i % 8 : i < 48 ? 64 + i - 40 : i < 53 ? 82 + i - 48 : i == 53 ? 91 : 93;
}
// A complete, alternating panel. 0x96 on a grid cell is reserved for the
// per-event timing light. On/off side lamps and every zero count too.
constexpr Packet light(unsigned i, unsigned phase) {
    return {0x19, 0x90, note(i), Byte(i < 40 ? 1 + (i * 3 + phase % 2 * 47) % 126 : (i + phase) % 2)};
}
constexpr Packet response(unsigned n, Packet p) {
    return {0x19, 0x96, Byte(n % 40), Byte(1 + ((hash(fnv, p) ^ (n / 40)) % 126))};
}
constexpr int strength(unsigned n) {
    return n == 16 ? 32 : n == 17 ? 64 : n == 24 ? 96 : n == 25 ? 127 : 0;
}
struct Keys {
    bool pressed[128]{}, sounding[128]{}, pads[128]{}, pedal{};
    unsigned held{}, down{}, pad{}, struck[4]{}, knobs{}, unknown{};
    void release() {
        for (unsigned n = 0; n < 128; ++n)
            pressed[n] = sounding[n] = pads[n] = false;
        pedal = false;
        down = held = pad = 0;
    }
    void apply(Packet p) {
        const unsigned n = p[2];
        bool on = p[1] == 0x90 && p[3];
        if (p[0] >> 4) {
            if (p[1] == 0xb0 && n == 55) {
                ++knobs;
                return;
            }
            if (p[1] != 0x90 && p[1] != 0x80) {
                ++unknown;
                return;
            }
            if (on && strength(n))
                ++struck[(strength(n) - 1) / 32];
            if (pads[n] != on) {
                pads[n] = on;
                if (on)
                    ++pad;
                else
                    --pad;
            }
        } else if (p[1] == 0xb0 && n == 64) {
            pedal = p[3] >= 64;
            if (!pedal)
                for (unsigned i = 0; i < 128; ++i)
                    if (!pressed[i] && sounding[i]) {
                        sounding[i] = false;
                        --held;
                    }
        } else if (p[1] == 0x90 || p[1] == 0x80) {
            if (pressed[n] != on) {
                pressed[n] = on;
                if (on)
                    ++down;
                else
                    --down;
            }
            if (on && !sounding[n]) {
                sounding[n] = true;
                ++held;
            }
            if (!on && !pedal && sounding[n]) {
                sounding[n] = false;
                --held;
            }
        } else
            ++unknown;
    }
};
} // namespace duet
