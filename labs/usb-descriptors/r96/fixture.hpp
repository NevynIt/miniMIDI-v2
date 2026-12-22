#pragma once
// Offline bus double. This file and the captured descriptors stay off Alpha.
#include "host.hpp"
#include "../r79/fixtures.hpp"
#include <vector>

namespace r96::fixture {
struct Bus {
    bool allow = true, native = true;
    unsigned starts{}, deviceCalls{}, hostCalls{}, space = 128, flushes{};
    std::vector<Packet> sent;
    std::vector<Byte> indices;
    bool device() { return native; }
    bool pio() {
        ++starts;
        return allow;
    }
    void serviceDevice() { ++deviceCalls; }
    void serviceHost() { ++hostCalls; }
    void flush(Byte) { ++flushes; }
    bool write(Byte idx, const Packet& p) {
        if (!space)
            return false;
        --space;
        indices.push_back(idx);
        sent.push_back(p);
        return true;
    }
};

// Modeled CDC interfaces for Bravo Bench Link (no serial strings or board IDs).
constexpr Byte bravo[] = {9,  2, 75, 0,  2, 1, 0, 128, 50, 8,   11, 0, 2, 2,   2, 0,  0, 9, 4,
                          0,  0, 1,  2,  2, 0, 0, 5,   36, 0,   32, 1, 5, 36,  1, 0,  1, 4, 36,
                          2,  2, 5,  36, 6, 0, 1, 7,   5,  129, 3,  8, 0, 16,  9, 4,  1, 0, 2,
                          10, 0, 0,  0,  7, 5, 2, 2,   64, 0,   0,  7, 5, 130, 2, 64, 0, 0};
constexpr Packet key{9, 144, 62, 99}, pedal{11, 176, 64, 127}, pad{25, 144, 27, 127}, knob{27, 176, 55, 127},
    off{8, 128, 62, 0}, up{24, 128, 27, 0};

struct Rig {
    Bus bus;
    Host<Bus> host{bus};
    bridge::inventory::Hub hub{};
    Port ports[5]{};
    uint32_t epochs[5]{};
    // Feed the same class scanner as the Pico, then derive MIDI jack counts
    // using R79's descriptor parser, with no audio stream reservations.
    bool plug(unsigned a, uint16_t vid, uint16_t pid, bridge::Bytes cfg) {
        using namespace bridge::inventory;
        auto& p = ports[a];
        if (!p.describe(cfg.data(), cfg.size()) ||
            hub.attach(a, a, vid, pid, cfg, 0, epochs[a]) != Result::Ok)
            return false;
        p.mounted = true;
        if (!p.midi)
            return true;
        unsigned rx = 0, tx = 0;
        auto* n = hub.find(epochs[a]);
        for (unsigned j = 0; j < n->count; ++j) {
            auto k = n->options[j].kind;
            rx += k == Kind::MidiIn || k == Kind::Panel;
            tx += k == Kind::MidiOut || k == Kind::Panel;
        }
        return host.mount(a - 1, vid, pid, rx, tx) != 0;
    }
    bool start() {
        auto& card = replay::fixtures[0];
        return host.begin(true) && plug(1, 0x2e8a, 0x000a, bravo) &&
               plug(2, card.vid, card.pid, card.config) && ports[1].cdc && !ports[1].midi && ports[2].audio &&
               !ports[2].midi && !host.online(Origin::Apc) && !host.online(Origin::Guest) &&
               !hub.usage().streams;
    }
    bool controller(bool sim = true) {
        auto& f = replay::fixtures[2];
        return plug(3, sim ? 0xf00d : f.vid, sim ? 0x0096 : f.pid, f.config);
    }
    bool unplug() {
        ports[3] = {};
        return hub.detach(epochs[3]) == bridge::inventory::Result::Ok && host.detach(host.token(2));
    }
};
// A fixed LED snapshot for the web replay. The linked firmware calls
// live::panelPacket() with the actual lamp values, checked in test.cpp.
inline Packet lamp(unsigned i) {
    const auto n = i < 40 ? i : i < 48 ? 64 + i - 40 : i < 53 ? 82 + i - 48 : i == 53 ? 91 : 93;
    return Packet{0x19, 0x90, Byte(n), Byte(i % 7)};
}
} // namespace r96::fixture
