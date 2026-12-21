#include "rig.hpp"
#include <initializer_list>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace views;
static void test() {
    Rack rack{};
    assert(rack.init());
    assert(rack.advance(0) == Error::window);
    assert(rack.advance(32) == Error::ok);
    Report a, b;
    rack.report(a);
    assert(a.running == 5 && a.cables == 17 && a.revision == 1 && a.held[0][0] == 1);
    assert(!rack.available(19) && rack.pairMask(20, 22) == 4);
    assert(rack.change(Connect, 0, 19, 1) == Error::port);
    assert(rack.change(Cut, 256, 4, 1) == Error::port);
    assert(rack.change(Connect, 22, 5, 1) == Error::port);
    assert(rack.change(Connect, 0, 22, 1) == Error::port);
    assert(rack.change(Cut, 0, 4, 0) == Error::stale);
    assert(rack.change(Fill, 6, 23, 1) == Error::port);
    assert(rack.change(Connect, 0, 4, 1) == Error::ok); // no-op
    assert(rack.change(Join, 0, 0, 1) == Error::ok);
    assert(rack.change(Connect, 0, 19, 1) == Error::busy);
    rack.report(b);
    assert(!memcmp(&a, &b, sizeof(a)));
    assert(rack.advance(32) == Error::ok);
    rack.report(b);
    assert(b.running == 6 && b.cables == 17 && b.revision == 2);
    assert(!memcmp(a.routes, b.routes, sizeof(a.routes)));
    assert(!memcmp(a.held, b.held, sizeof(a.held)));
    assert(!b.receipts && b.connected == (1u << ports) - 1);
    assert(rack.change(Join, 0, 0, 2) == Error::ok);
    assert(rack.change(Fill, 20, 23, 1) == Error::stale);
    // Exercise every logical pair, including crossed stereo and MIDI fan-in.
    unsigned pairs = 0;
    for (Id f = 0; f < ports; ++f)
        for (Id t = 0; t < ports; ++t) {
            unsigned before = rack.pairMask(f, t);
            if (before == 4) continue;
            ++pairs;
            Id g = rack.jack[f].pair;
            Id u = rack.jack[f].role == Sender ? t : rack.jack[t].pair;
            auto apply = [&](Action op, unsigned mask, bool second = false) {
                unsigned rev = rack.engine.stats().revision;
                unsigned old = rack.pairMask(f,t);
                assert(rack.change(op, second ? g : f, second ? u : t, rev) == Error::ok);
                assert(rack.pairMask(f,t) == old);
                assert(rack.advance(32) == Error::ok);
                assert(rack.engine.stats().revision == rev + (mask != old));
                assert(rack.pairMask(f,t) == mask);
            };
            apply(Clear, 0); apply(Connect, 1); apply(Fill, 3); apply(Cut, 2);
            apply(Fill, 3); apply(Cut, 1, true); apply(Clear, 0); apply(Clear, 0);
        }
    assert(pairs == 36);
    // An intentional hot cut can lose an off. View-only operations must not
    // repair this. Panic is the explicit escape.
    assert(rack.synth[0].owners[0].voices[0].velocity);
    rack.wantKey = false;
    assert(rack.advance(64) == Error::ok);
    rack.report(b);
    assert(b.held[0][0]);
    rack.silence(true);
    rack.report(b);
    for (auto &row : b.held) for (auto key : row) assert(!key);
    assert(rack.change(Fill, 0, 4, b.revision) == Error::ok);
    assert(rack.advance(64) == Error::ok);
    rack.silence(false);
    assert(rack.advance(64) == Error::ok);
    rack.report(b);
    assert(!b.receipts && !b.held[0][0] && rack.pairMask(0,4)==3);
    std::printf("36 pairs, empty, either half, full, stale, offline, busy, range, type, direction, hot cut, Panic passed\n");
}

static void dense() {
    Rack rack{};
    assert(rack.init());
    rack.silence(true);
    auto step = [&]() { assert(rack.advance(32) == Error::ok); };
    auto apply = [&](Action op, unsigned a, unsigned b) {
        assert(rack.change(op, a, b, rack.engine.stats().revision) == Error::ok);
        step();
    };
    step();
    apply(Join, 0, 0);
    for (Id a = 0; a < ports; ++a)
        for (Id b = 0; b < ports; ++b)
            if (rack.pairMask(a, b) < 4) apply(Fill, a, b);
    while (rack.phase) step();
    rack.silence(false);
    rack.wantKey = true;
    for (unsigned f = 0; f < loop; f += 32) {
        if (f == 91200) rack.wantKey = false;
        step();
    }
    Report s;
    rack.report(s);
    assert(s.cables == 72 && s.attacks == 96 && s.releases == 96);
    assert(!s.skips && !s.drops && !s.clips);
    for (auto &row : s.held) for (auto key : row) assert(!key);
    std::printf("All 72 cables, 192 deliveries, no drops, orphans or clips. High water %u\n", s.highWater);
}

template<class T> void dump(const T *data, size_t count = 1) {
    if (std::fwrite(data, sizeof(T), count, stdout) != count) std::abort();
}
int main(int argc, char **argv) {
    if (argc == 1) { test(); dense(); return 0; }
    assert(argc == 3);
    const unsigned width = unsigned(std::atoi(argv[1])), variant = unsigned(std::atoi(argv[2]));
    assert((width == 32 || width == 64) && variant <= 3);
    Rack rack{};
    assert(rack.init());
    dump(rack.jack, ports);
    for (unsigned frame = 0; frame < 192000; frame += width) {
        auto apply = [&](Action op, unsigned f = 0, unsigned t = 0) {
            if (rack.change(op, f, t, rack.engine.stats().revision) != Error::ok) std::abort();
        };
        if (variant && frame == 69632) apply(Join);
        if (variant == 2 && frame == (width == 32 ? 70304u : 70336u)) apply(Cut, 6, 23);
        if (variant == 3 && frame == 76800) apply(Connect, 3, 19);
        if (variant == 3 && frame == 80000) apply(Fill, 20, 22);
        if (frame == 182400) rack.wantKey = false;
        if (rack.advance(width) != Error::ok) return 1;
        Report report;
        rack.report(report);
        dump(&report);
        dump(rack.log, rack.receipts);
        for (auto &s : rack.synth)
            for (Id p : {s.left, s.right}) dump(rack.engine.block(p).pcm, width);
        for (Id p : rack.sinks) dump(rack.engine.block(p).pcm, width);
    }
}
