// The same deterministic rehearsal runs in native tests and the web lab.
#include "fixture.hpp"
#include <cstdio>

extern "C" const char* r96Replay(int pressure) {
    using namespace r96;
    using namespace r96::fixture;
    Rig rig;
    auto& h = rig.host;
    if (!rig.start() || !rig.controller())
        return "{}";
    Lamps lamps;
    auto redraw = [&](bool block) {
        for (unsigned i = 0; i < 8; ++i) {
            rig.bus.space = !i && block ? 0 : 8;
            lamps.paint(h, Origin::Sim, lamp);
            h.poll();
        }
    };
    redraw(false);
    const auto first = h.session(Origin::Sim);
    unsigned retired = 0, n = 0, notes[4]{}, gestures = 0;
    auto block = [&] {
        h.drain([&](Origin o, uint32_t id) { retired += o == Origin::Sim && id == first; },
                [&](const Event& e) {
                    if (e.origin != Origin::Sim)
                        return;
                    if (e.cable)
                        ++gestures;
                    else if (e.status == 144 && e.data2 && n < 4)
                        notes[n++] = e.data1;
                });
    };
    h.receive(first, key, 0);
    h.receive(first, pedal, 25000);
    h.receive(first, pad, 50000);
    h.receive(first, up, 100000);
    block();
    for (int i = 0; i < (pressure ? 32 : 1); ++i)
        h.receive(first, {9, 144, 41, 90}, 120000 + i);
    if (pressure) {
        h.receive(first, off, 121000); // lost release forces an origin change
    } else if (!rig.unplug() || !rig.controller())
        return "{}";
    block();
    auto second = h.session(Origin::Sim);
    auto before = rig.bus.sent.size();
    redraw(true);
    h.receive(second, knob, 145000);
    unsigned us = 300000;
    for (unsigned note : {69u, 72u, 74u}) {
        h.receive(second, {9, 144, Byte(note), 90}, us);
        h.receive(second, {8, 128, Byte(note), 0}, us + 110000);
        us += 150000;
        block();
    }
    static char buf[300];
    auto& c = h.count[slot(Origin::Sim)];
    std::snprintf(
        buf, sizeof buf,
        R"({"notes":[%u,%u,%u,%u],"gestures":%u,"old":%u,"fresh":%u,"retired":%u,"stale":%u,"drops":%u,"busy":%u,"repaint":%u,"apcRx":%u,"streams":%u})",
        notes[0], notes[1], notes[2], notes[3], gestures, unsigned(first), unsigned(second), retired,
        unsigned(h.stale), unsigned(c.drops), unsigned(c.busy), unsigned(rig.bus.sent.size() - before),
        unsigned(h.count[0].rx[0] + h.count[0].rx[1]), rig.hub.usage().streams);
    return buf;
}
