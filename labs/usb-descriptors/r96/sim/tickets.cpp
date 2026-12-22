// Optional compile test against Audio Buffers' actual R97 producer header.
// No audio backend. No GPIO. A clamp just increments a counter.
#include "../fixture.hpp"
#include "speaker.hpp"
#include <cassert>
#include <cstdio>

namespace {
using namespace r96;
struct Sink {
    unsigned cuts{};
    void clamp() { ++cuts; }
} sink;
r97::Speaker<Sink> speaker(sink);
r97::Buttons buttons;
Ticket observe(const Event& e) {
    auto t = (e.origin == Origin::Apc && e.cable == 1) ? buttons.observe(speaker, e.status, e.data1, e.data2)
                                                       : speaker.stamp();
    return {t.epoch, t.play};
}
void unplug(Origin o) {
    if (o == Origin::Apc)
        buttons = {};
}
} // namespace
int main() {
    using namespace r96::fixture;
    Bus bus;
    Host h(bus);
    h.observe = observe;
    h.disconnected = unplug;
    assert(h.begin(true));
    auto id = h.mount(0, 0x09e8, 0x004e, 2, 2);
    auto guest = h.mount(1, 0x1111, 0x2222, 1, 1);
    // Keep an old attack queued on a different session through Panic.
    const Packet shift{25, 144, 98, 127}, stop{25, 144, 81, 127}, play{25, 144, 91, 127};
    assert(h.receive(guest, key, 0));
    for (unsigned i = 0; i < 32; ++i)
        assert(h.receive(id, key, i));
    assert(!h.receive(id, shift, 50));
    assert(!h.receive(h.token(0), stop, 51));
    assert(sink.cuts && speaker.stamp().epoch == 1);
    unsigned old = 0;
    auto retire = [](Origin, uint32_t) {};
    h.drain(retire, [&](const Event& e) {
        assert(e.origin == Origin::Guest && e.epoch != speaker.stamp().epoch && !e.play);
        ++old;
    });
    assert(old == 1 && h.stale == 32);
    assert(h.detach(h.token(0)) && !buttons.shift && !buttons.stop);
    id = h.mount(0, 0x09e8, 0x004e, 2, 2);
    assert(h.receive(guest, {9, 144, 91, 127}, 70));
    assert(h.receive(id, play, 71) && h.receive(id, play, 72));
    unsigned fresh = 0, armed = 0;
    h.drain(retire, [&](const Event& e) {
        assert(e.epoch == speaker.stamp().epoch);
        if (e.play) {
            assert(e.us == 71);
            ++armed;
        }
        ++fresh;
    });
    assert(fresh == 3 && armed == 1);
    puts("R97 header • Shift + Stop reached the clamp despite a full APC lane. Old guest ticket stale. "
         "Exactly one trusted fresh Play.");
}
