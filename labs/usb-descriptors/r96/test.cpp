#include "fixture.hpp"
#include "live.hpp"
#include <cassert>
#include <cstdio>
#include <thread>

using namespace r96;
using namespace r96::fixture;
extern "C" const char* r96Replay(int);

namespace {
void gates() {
    for (bool power : {false, true}) {
        Bus b;
        b.allow = false;
        Host h(b);
        assert(h.begin(power) && !h.hosting() && b.starts == unsigned(power));
        assert(h.pc() && !h.mount(0, 0x09e8, 0x004e, 2, 2));
        for (int i = 0; i < 1000; ++i)
            h.poll();
        assert(b.deviceCalls == 1000 && !b.hostCalls);
    }
    Rig r;
    assert(r.start());
    assert(!r.host.mount(1, 0x09e8, 0x004e, 2, 1));
    assert(!r.host.mount(1, 0xf00d, 0x0096, 1, 2));
    assert(!r.host.online(Origin::Guest));
    assert(r.controller(false));
    assert(!r.host.mount(0, 0x09e8, 0x004e, 2, 2));
    assert(r.ports[3].midi && r.hub.usage().nodes == 3 && !r.hub.usage().streams);
    assert(r.unplug() && r.hub.usage().nodes == 2 && !r.host.online(Origin::Apc));
    assert(r.controller() && r.host.online(Origin::Sim) && !r.host.online(Origin::Apc));
    auto& p = r.ports[3];
    assert(!p.describe(bravo, 5) && !p.mounted && !p.midi);
    puts("Gates • off + failed PIO each kept 1000 native polls. Model • Bravo CDC + R79 audio → mk2 → absent "
         "→ Sim. Zero audio opens.");
}
void ordering() {
    Bus b;
    Host h(b);
    assert(h.begin(true));
    auto a = h.mount(0, 0x09e8, 0x004e, 2, 2), g = h.mount(1, 0xcafe, 0x4052, 2, 2), pc = h.pc(),
         sim = h.mount(2, 0xf00d, 0x0096, 2, 2), replay = h.replay();
    assert(a && g && pc && sim && replay);
    struct Row {
        uint32_t id;
        Packet p;
        uint32_t us;
    };
    const Row seq[] = {{a, key, 0xfffffffeu},
                       {g, key, 0xfffffffeu},
                       {pc, {0x39, 144, 61, 11}, 0xffffffffu},
                       {a, pedal, 3},
                       {sim, pad, 4},
                       {replay, knob, 4},
                       {a, off, 5},
                       {a, up, 6}};
    for (auto& e : seq)
        assert(h.receive(e.id, e.p, e.us));
    for (auto p :
         {Packet{0x29, 144, 64, 80}, Packet{9, 128, 60, 0}, Packet{0, 0, 0, 0}, Packet{9, 144, 62, 255}})
        assert(!h.receive(a, p, 7));
    assert(!h.receive(g, pad, 8));
    unsigned i = 0;
    h.drain([](Origin, uint32_t) { assert(false); },
            [&](const Event& e) {
                auto& x = seq[i++];
                assert(e.session == x.id && h.session(e.origin) == x.id && e.cable == x.p[0] >> 4 &&
                       e.status == x.p[1] && e.data1 == x.p[2] && e.data2 == x.p[3] && e.us == x.us);
            });
    assert(i == std::size(seq));
    assert(h.count[0].rx[0] == 3 && h.count[0].rx[1] == 1 && h.count[3].rx[1] == 1 && h.count[4].rx[1] == 1);
    assert(!h.sendLamp(g, lamp(1)) && !h.sendLamp(pc, lamp(1)) && !h.sendLamp(replay, lamp(1)));
    assert(!h.sendLamp(a, key) && !h.sendLamp(a, knob) && !h.sendLamp(a, {0x19, 144, 98, 1}));
    assert(h.sendLamp(sim, lamp(0)) && h.sendLamp(a, lamp(1)));
    h.poll();
    assert((b.indices == std::vector<Byte>{2, 0}) && b.flushes == 2);
    assert(h.detach(pc) && h.detach(g) && h.session(Origin::Apc) == a);
    puts("FIFO • five origins ordered across time wrap. Native, guest, Sim and Replay stay separate. Wrong "
         "cables, malformed events and lamp targets rejected.");
}
void saturation() {
    Bus b;
    Host h(b);
    assert(h.begin(true));
    auto a = h.mount(0, 0x09e8, 0x004e, 2, 2);
    auto g = h.mount(1, 0x1111, 0x2222, 1, 1);
    auto pc = h.pc(), sim = h.mount(2, 0xf00d, 0x0096, 2, 2), replay = h.replay();
    unsigned retire = 0, dispatch = 0;
    auto lose = [&](Origin o, uint32_t id) {
        assert(o == Origin::Apc && id == a);
        ++retire;
    };
    auto next = [&](const Event& e) {
        assert(e.session != a);
        ++dispatch;
    };
    h.drain(lose, next);
    for (unsigned i = 0; i < 32; ++i) {
        for (auto id : {a, pc, sim})
            assert(h.receive(id, key, i));
        if (i < 16)
            for (auto id : {g, replay})
                assert(h.receive(id, key, i));
    }
    assert(h.detach(a));
    auto fresh = h.mount(0, 0x09e8, 0x004e, 2, 2);
    assert(fresh && !h.detach(a) && !h.receive(a, key, 0) && !h.sendLamp(a, lamp(0)));
    h.drain(lose, next, 0);
    assert(retire == 1 && !dispatch);
    h.drain(lose, next);
    assert(dispatch + h.stale == 64);
    assert(h.receive(fresh, off, 100));
    h.drain(lose, next);
    assert(dispatch == 96 && h.stale == 32);
    h.drain(lose, next);
    assert(dispatch == 97 && retire == 1);
    for (unsigned n = 0; n < 16; ++n)
        assert(h.receive(g, key, n));
    assert(!h.receive(g, off, 16));
    assert(!h.receive(g, key, 17) && h.token(1) != g && h.count[1].drops == 1);
    assert(h.receive(fresh, key, 17));
    h.drain(
        [&](Origin o, uint32_t id) {
            assert(o == Origin::Guest && id == g);
            ++retire;
        },
        next);
    assert(h.stale == 48 && dispatch == 98 && retire == 2);
    puts("128/128 queued • retire with zero dequeue budget. 32 stale blocked, 96 other events intact. Guest "
         "overflow renewed Guest only.");
}

void redraw() {
    static live::Panel p;
    p.init();
    Rig r;
    assert(r.start() && r.controller(false));
    auto& h = r.host;
    auto a = h.token(2);
    Lamps leds;
    auto read = [](unsigned i) { return live::panelPacket(i, p.lamp(i)); };
    for (unsigned pass = 0; pass < 2; ++pass) {
        for (unsigned t = 0; t < 8; ++t) {
            r.bus.space = !t ? 0 : 8;
            auto before = r.bus.sent.size();
            leds.paint(h, Origin::Apc, read);
            h.poll();
            assert(r.bus.sent.size() - before <= 8);
            h.complete(2, 4 * (r.bus.sent.size() - before));
        }
        assert(r.bus.sent.size() == (pass + 1) * 55);
        for (unsigned j = 0; j < 55; ++j)
            assert(r.bus.sent[55 * pass + j] == read(j));
        r.bus.space = 64;
        leds.paint(h, Origin::Apc, read);
        assert(r.bus.sent.size() == (pass + 1) * 55);
        if (!pass) {
            assert(r.unplug() && r.controller(false));
            assert(!h.sendLamp(a, read(0)));
        }
    }
    auto& c = h.count[0];
    assert(c.tx == 110 && c.completed == 110 && c.busy == 2 && r.bus.flushes == 14);
    puts("Live lamps • all 55 exact Panel packets twice, including off. Two stalls retried. 8 writes/tick, 7 "
         "writable ticks per repaint.");
}
void endToEnd() {
    static live::Panel p;
    p.init();
    Rig r;
    assert(r.start() && r.controller(false));
    auto& h = r.host;
    auto& m = p.m;
    auto a = h.token(2), g = h.mount(0, 0x1234, 0x5678, 1, 1), pc = h.pc();
    Live live{p};
    int16_t pcm[96]{};
    auto step = [&] {
        live.block(h);
        m.render(pcm, 48);
    };
    auto send = [&](uint32_t id, Packet pkt) { assert(h.receive(id, pkt, m.frames / 48 * 1000)); };
    auto down = [&](int src) {
        for (auto& v : m.voice)
            if (v.src == src && v.key == 62 && v.held)
                return true;
        return false;
    };
    send(a, {0x19, 144, 91, 127});
    send(a, {0x18, 128, 91, 0});
    send(a, key);
    send(a, pedal);
    send(a, {0x19, 144, 98, 127});
    send(g, key);
    send(pc, key);
    step();
    assert(m.seq.transport().playing && down(6) && down(0) && down(1) && down(2) && p.shift);
    send(a, off);
    step();
    assert(down(0) && m.pedal[0]);
    assert(h.detach(pc));
    step();
    assert(!down(2) && down(6) && down(0) && down(1) && p.shift);
    send(a, {9, 144, 41, 95});
    assert(r.unplug() && r.controller(false));
    step();
    assert(!p.shift && !p.pressed[98] && !m.pedal[0] && !down(0) && down(1) && down(6) && h.stale == 1);
    for (auto& v : m.voice)
        assert(v.key != 41 || !v.held);
    a = h.token(2);
    send(a, key);
    step();
    assert(down(0) && down(1) && down(6) && m.seq.transport().playing);
    assert(h.detach(g));
    step();
    assert(down(0) && !down(1) && down(6));
    send(a, {0x19, 144, 98, 127});
    send(a, {0x19, 144, 81, 127});
    step();
    assert(m.panic && !m.seq.transport().playing);
    send(a, {0x18, 128, 98, 0});
    send(a, {0x18, 128, 81, 0});
    send(a, {0x19, 144, 93, 127});
    step();
    assert(m.panic && !m.recording);
    for (auto v : pcm)
        assert(!v);
    send(a, {0x19, 144, 91, 127});
    step();
    assert(!m.panic && !p.shift && !p.pressed[81] && m.seq.transport().playing && !m.drops);
    puts("APC Live • overlapping D4 from Keys, Guest, PC and Seq. PC down → APC pull with pedal → fresh D4 → "
         "guest pull. Seq survives. Panic silent until Play.");
}
void threaded() {
    // At most 16 unconsumed per source. Exercise the real two-core mailbox
    // with an independent producer and consumer, including many FIFO wraps.
    Bus b;
    Host h(b);
    assert(h.begin(true));
    auto a = h.mount(0, 0x09e8, 0x004e, 2, 2);
    auto g = h.mount(1, 0x1111, 0x2222, 1, 1);
    constexpr unsigned size = 200000;
    std::atomic<unsigned> received{};
    std::thread producer([&] {
        for (unsigned n = 0; n < size; n++) {
            while (n - received.load() >= 32)
                std::this_thread::yield();
            assert(h.receive(n % 2 ? a : g, key, n));
        }
    });
    while (received.load() < size)
        h.drain([](Origin, uint32_t) { assert(false); },
                [&](const Event& e) {
                    unsigned n = received.load();
                    assert(e.us == n && e.session == (n % 2 ? a : g));
                    received.store(n + 1);
                });
    producer.join();
    assert(!h.stale);
    puts("Two desktop threads • 200000 interleaved APC-shaped and guest packets, exact order.");
}
} // namespace
int main() {
    gates();
    ordering();
    saturation();
    redraw();
    endToEnd();
    threaded();
    puts(r96Replay(0));
    puts(r96Replay(1));
}
