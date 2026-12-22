// Desktop service budget only. No Pico cycle estimates from host wall time.
#include "fixture.hpp"
#include "live.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>

int main() {
    using namespace r96;
    using namespace r96::fixture;
    using Clock = std::chrono::steady_clock;
    static live::Panel p;
    constexpr unsigned ticks = 16000;
    Rig rig;
    auto& h = rig.host;
    assert(rig.start() && rig.controller());
    auto id = h.session(Origin::Sim);
    rig.bus.sent.reserve(8 * ticks);
    rig.bus.indices.reserve(8 * ticks);
    Lamps redraw;
    p.init();
    Live inputs{p};
    int16_t pcm[96]{};
    unsigned peak = 0;
    uint64_t hostNS[ticks], renderNS[ticks];
    for (unsigned t = 0; t < ticks; ++t) {
        auto start = Clock::now();
        auto send = [&](Packet pkt) { assert(h.receive(id, pkt, 1000 * t)); };
        if (!t) {
            send({25, 144, 91, 127});
            send({24, 128, 91, 0});
        }
        if (t % 250 == 0) {
            send(key);
            send(pedal);
        }
        if (t % 250 == 100)
            send(off);
        if (t % 250 == 200)
            send({11, 176, 64, 0});
        send({27, 176, 55, Byte(t % 2 ? 1 : 127)});
        // Saturate color changes, intermittently hold the wire busy.
        rig.bus.space = t % 17 ? 8 : 0;
        redraw.paint(h, Origin::Sim, [&](unsigned i) {
            auto packet = lamp(i);
            packet[3] = Byte((i + t) % 128);
            return packet;
        });
        h.poll();
        auto core1 = Clock::now();
        inputs.block(h);
        p.m.render(pcm, 48);
        auto end = Clock::now();
        hostNS[t] = std::chrono::duration_cast<std::chrono::nanoseconds>(core1 - start).count();
        renderNS[t] = std::chrono::duration_cast<std::chrono::nanoseconds>(end - core1).count();
        for (auto sample : pcm)
            peak = std::max(peak, unsigned(std::abs(int(sample))));
    }
    const auto& c = h.count[slot(Origin::Sim)];
    assert(c.rx[0] == 256 && c.rx[1] == ticks + 2 && c.tx && c.busy && !c.drops && !h.stale);
    assert(!p.m.drops && !p.m.seq.stats().overflow && !p.m.pedal[0] && peak && p.m.frames == ticks * 48);
    for (auto& v : p.m.voice)
        assert(v.src != 0 || !v.held);
    printf("Desktop • %u × 48 frames, %u Sim packets, %u lamp writes, %u stalls, 0 queue or music drops, "
           "peak %u.\n",
           ticks, unsigned(c.rx[0] + c.rx[1]), unsigned(c.tx), unsigned(c.busy), peak);
    auto report = [](const char* label, auto& a) {
        std::sort(std::begin(a), std::end(a));
        printf("%s desktop wall time in us, median %.3f, p99 %.3f, max %.3f.\n", label, a[ticks / 2] / 1000.,
               a[ticks * 99 / 100] / 1000., a[ticks - 1] / 1000.);
    };
    report("Modelled USB service", hostNS);
    report("Live dispatch and render", renderNS);
}
