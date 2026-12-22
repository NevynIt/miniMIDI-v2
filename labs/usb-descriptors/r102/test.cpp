#include "phrase.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
#include <cstring>
#include <algorithm>
#include "panel.inc"

extern "C" const char *r102Trace(unsigned, unsigned);
using namespace duet;
struct Sink {
    std::vector<Packet> out;
    bool device() { return true; }
    bool pio() { return true; }
    void serviceHost() {}
    void serviceDevice() {}
    bool write(Byte idx, Packet packet) {
        assert(idx == 0);
        out.push_back(packet);
        return true;
    }
    void flush(Byte) {}
};
int main() {
    reference::Panel live;
    for (unsigned i=0;i<55;++i) {
        assert(reference::noteAt(i)==note(i));
        for (unsigned phase:{0,1}) {
            auto msg=light(i,phase);
            assert(reference::panelPacket(i,(msg[1]<<8)|msg[3])==msg);
        }
    }
    for(auto pad:{16,17,24,25}) {
        auto actual=live.hit(reference::coord(pad));
        assert(actual.index==0 && actual.velocity==strength(pad));
    }
    Sink bus;
    Host<Sink> h(bus);
    assert(h.begin(true));
    assert(!h.mount(0, 0xf00d, 0x96, 1, 1));
    auto id = h.mount(0, 0xf00d, 0x96, 2, 2);
    assert(id && id == h.session(Origin::Sim) && !h.online(Origin::Apc));
    Lamps lights;
    for (unsigned phase = 0; phase < 3; ++phase) {
        lights.next = 0;
        for (int i = 0; i < 7; ++i) {
            lights.paint(h, Origin::Sim, [=](unsigned n) { return light(n, phase); });
            h.poll();
        }
        assert(bus.out.size() == 55 * (phase + 1));
        for (unsigned n = 0; n < 55; ++n)
            assert(bus.out[55 * phase + n] == light(n, phase));
    }
    assert(!h.receive(id, badCable, 0));
    Keys k;
    unsigned stamp = fnv, events = 0;
    for (unsigned m = 0; m < 8; ++m)
        for (auto &hit : bar) {
            auto p = hit.p;
            assert(h.receive(id, p, hit.us + m * period));
            h.drain([](Origin, unsigned) { assert(false); },
                    [&](Event e) {
                        assert(e.session == id && e.origin == Origin::Sim);
                        assert(e.cable == p[0] >> 4 && e.status == p[1] && e.data1 == p[2] &&
                               e.data2 == p[3]);
                        k.apply(p);
                        if (hit.us == 306250)
                            assert(k.pedal && k.held == 3 && !k.down);
                        if (hit.us == 790200)
                            assert(!k.pedal && !k.held);
                        assert(h.sendLamp(id, response(events, p)));
                        stamp = hash(stamp, p);
                        ++events;
                    });
        }
    assert(stamp == 0xae615145 && events == 192 && !k.pedal && !k.held && !k.down && !k.pad);
    for (auto count : k.struck)
        assert(count == 8);
    assert(k.knobs == 16 && k.unknown == 0);
    for (auto p : hold)
        k.apply(p);
    assert(k.held == 3 && k.down == 2 && k.pedal && k.pad == 1);
    assert(h.receive(id, ghost, 0));
    assert(h.detach(id));
    auto next = h.mount(0, 0xf00d, 0x96, 2, 2);
    assert(next != id && !h.receive(id, ghost, 1));
    h.drain(
        [&](Origin o, unsigned old) {
            assert(o == Origin::Sim && old == id);
            k.release();
        },
        [](Event) { assert(false); });
    assert(!k.held && !k.pedal && !k.pad && h.stale == 1);
    for (int i = 0; i < 32; ++i)
        assert(h.receive(next, ghost, 0));
    assert(!h.receive(next, ghost, 0));
    h.drain([&](Origin, unsigned old) { assert(old == next); }, [](Event) { assert(false); });
    assert(h.stale == 33 && h.count[slot(Origin::Sim)].drops == 1);
    assert(!strcmp(r102Trace(2, 0), "{}") && !strcmp(r102Trace(1, 3), "{}"));
    for (unsigned load : {0, 1})
        for (unsigned run : {0, 1, 2}) {
            auto json = r102Trace(load, run);
            assert(strlen(json) > 8000);
            puts(json);
        }
}
