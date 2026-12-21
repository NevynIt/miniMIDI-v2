#include "rig.hpp"
#include <cstdio>
using namespace trial;
namespace {
Rig storage;
Rig &fresh(bool unison = false) {
    storage.~Rig();
    auto &r = *new (&storage) Rig();
    r.init(unison);
    return r;
}
void repaint(Rig &r) {
    const unsigned before = r.bus.writes;
    r.bus.stall = 2;
    for (int i = 0; i < 10; ++i)
        r.lampsOnce();
    assert(r.bus.writes == before + 55);
    for (int i = 0; i < 55; ++i)
        assert(r.bus.lights[live::noteAt(i)] == r.light(i));
    assert(r.paint.session == r.host.session(A));
}
void chord(Rig &r) {
    assert(!any(r.pcm));
    r.page(live::Device);
    r.tap(91);
    r.run();
    assert(r.p.page == live::Device && r.sink.armed() && r.gates(6, 62));
    for (auto o : {A, G, P}) {
        r.pedal(o, true);
        r.key(o, 62, 86 + slot(o));
    }
    r.run();
    assert(r.gates(14, 62, true) && r.gates(1, 62, true) && r.gates(2, 62, true));
    r.tap(live::coord(5)); // Focus Bell while the original key is down.
    r.page(live::Scenes);
    r.tap(83);              // Queue row B for the next bar.
    r.page(live::Mixer);
    for (auto o : {A, G, P})
        r.key(o, 62, 0);    // All three are held by separate pedals.
    r.press(98, true);
    r.press(86, true);
    r.run();
    assert(r.p.t == 5 && r.p.page == live::Mixer && r.p.shift && r.p.pressed[86]);
    assert(r.m.seq.head(2).pending == 1 && r.m.seq.head(2).slot == 0);
    for (auto o : {A, G, P}) {
        int src = keySource(o);
        assert(r.gates(src, 62) && !r.gates(src, 62, true) && r.m.pedal[src]);
#ifdef APC_LIVE_SAMPLES
        assert(r.samples(src, r.host.session(o)) == 1);
#endif
    }
    assert(r.gates(6, 62) && any(r.pcm) && !r.m.drops);
#ifdef APC_LIVE_SAMPLES
    assert(r.samples(6, 0) == 1);
#endif
}
void loss(Origin lost, unsigned kind) {
    auto &r = fresh(true);
    chord(r);
    repaint(r);
    const u32 old = r.host.session(lost);
    const auto pending = r.m.seq.pending();
    const auto seq = r.m.seq.transport();
    const auto at = r.block;
    unsigned stale = kind == 2 ? (lost == G ? 16 : 32) : 2;
    // The first stale packet must never reach the player, even if the driver
    // has already bound the next device to this same interface index.
    r.key(lost, 88, 123);
    for (unsigned j = 1; j < stale; ++j)
        r.pedal(lost, false);
    if (kind == 2) {
        assert(!r.offer(old, 0, 128, 62, 0));
        assert(r.host.count[slot(lost)].drops == 1);
    } else {
        r.detach(lost);
        if (kind)
            assert(r.mount(lost));
    }
    r.drain();
    assert(r.host.stale.load() == stale && !r.m.queued);
    assert(r.m.seq.pending() == pending && r.m.seq.transport().frame == seq.frame);
    assert(r.m.seq.transport().playing && !r.m.panic && r.gates(6, 62));
    assert(r.p.shift == (lost != A) && r.p.pressed[86] == (lost != A));
    for (auto o : {A, G, P}) {
        int src = keySource(o);
        assert(r.gates(src, 62) == (o != lost) && r.m.pedal[src] == (o != lost));
        assert(!r.gates(src, 88));
#ifdef APC_LIVE_SAMPLES
        assert(r.samples(src, o == lost ? old : r.host.session(o)) == (o != lost));
#endif
    }
#ifdef APC_LIVE_SAMPLES
    assert(r.samples(6, 0) && r.m.attacks.active() == 3);
#endif
    r.render();
    assert(any(r.pcm) && r.m.seq.transport().frame == seq.frame + 48);
    if (!kind)
        assert(r.mount(lost));
    const auto next = r.host.session(lost);
    assert(next != old && attached(next) && !r.host.detach(old));
    if (lost == A) {
        repaint(r);
        assert(r.bus.writes == 110);
        if (kind == 2) { // the physical switches are still down on overflow
            r.press(86, false);
            r.press(98, false);
        }
        r.page(live::Device);
        r.tap(live::coord(2));
    } else {
        r.press(86, false);
        r.press(98, false);
    }
    r.key(lost, 62, 95);
    r.run();
    int src = keySource(lost);
    assert(r.gates(src, 62, true) && !r.m.pedal[src]);
    // Late note-off, pedal and strike, plus a replay copied before renewal.
    assert(!r.offer(old, 0, 128, 62, 0) && !r.offer(old, 0, 176, 64, 127) &&
           !r.offer(old, 0, 144, 88, 120));
    r.x.dispatch({lost, 0, 128, 62, 0, false, 0, old, 42}, next);
    r.x.retire(r.p, lost, old);
    r.x.retire(r.p, lost == A ? P : A, next);
    r.run();
    assert(r.x.rejected == 1 && r.host.rejected == 3 && r.gates(src, 62, true));
    assert(!r.gates(src, 88) && !r.m.pedal[src] && r.gates(6, 62));
#ifdef APC_LIVE_SAMPLES
    assert(r.samples(src, next) && !r.samples(src, old));
#endif
    r.key(lost, 62, 0);
    for (auto o : {A, G, P})
        r.pedal(o, false);
    r.run();
    for (auto o : {A, G, P})
        assert(!r.gates(keySource(o), 62));
    assert(r.gates(6, 62));
    // Run past timestamp wrap and prove the same queued row arrives on time.
    for (; r.block < 2000;) {
        assert(r.m.seq.head(2).slot == 0);
        r.run();
    }
    assert(r.m.seq.head(2).slot == 0);
    r.run();
    assert(r.m.seq.head(2).slot == 1 && !r.m.seq.pending() && !r.m.drops && any(r.pcm));
    std::printf("%s,%s,%u,%u,%u,%u,%u,%u,%u,%u,96000\n",
                lost == A ? "APC" : lost == G ? "guest" : "PC",
                kind == 0 ? "detach" : kind == 1 ? "rebind" : "overflow",
                at * 48, old, next, stale, r.host.count[slot(lost)].drops, r.host.rejected, r.x.rejected,
                r.bus.writes);
}
#include "stress.inc"
} // namespace
int main() {
    gestures();
    for (unsigned offset = 0; offset < 48; ++offset) stalled(offset);
    std::fprintf(stderr, "PASS split sessions, held pads, preview, CC123, pedal fan-out, 48 blocked DMA positions with 128 + 64 inputs, Record and fresh Play\n");
    std::puts("source,case,frame,old,new,staleFIFO,overflow,lateIngress,lateCopy,lampsTotal,sceneFrame");
    for (unsigned kind : {0, 1, 2})
        for (auto o : {A, G, P})
            loss(o, kind);
}
