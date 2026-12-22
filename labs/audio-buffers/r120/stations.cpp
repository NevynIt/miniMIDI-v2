#include "fixture.hpp"
#include "ring.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>

using namespace r120;
using namespace r120::fixture;
namespace {
Station<Role::A> a;
Station<Role::B> b;
Station<Role::C> c;
Station<Role::D> d;
Ring lane[3];
Wire in[3], tx[3];

void take(uint32_t run, uint32_t total, bool late) {
    constexpr uint32_t skip = 20;
    a.begin(run);
    b.begin(run);
    c.begin(run);
    d.begin(run);
    // Keep old backing memory across takes. Only freshly primed blocks
    // are readable, and a missed publication must never validate as new.
    for (unsigned k = 0; k < Hop; ++k) {
        a.prime(k, tx[0]);
        b.prime(k, tx[1]);
        c.prime(k, tx[2]);
        for (unsigned j = 0; j < 3; ++j)
            lane[j].write(k, tx[j]);
    }
    uint32_t positions = 0;
    for (uint32_t k = 0; k < total; ++k) {
        positions |= 1u << (Ring::position(k) / 128);
        uint32_t written = (k + 1) * BlockWords;
        assert(!Ring::stale(k, written) && Ring::stale(k, written + Ring::Size));
        for (unsigned j = 0; j < 3; ++j)
            lane[j].read(k, in[j]);
        if (late && k == skip) {
            Stereo wet{};
            wet.pcm[0] = 42;
            assert(!Input(&in[2], c.plan.peer(Role::C), k).read(Main, wet));
            for (auto v : wet.pcm)
                assert(v == 0);
        }
        a.step(k, in, in + 1, in + 2, tx);
        b.step(k, in, in + 1, in + 2, tx + 1);
        c.step(k, in, in + 1, in + 2, tx + 2);
        d.step(k, in, nullptr, nullptr, nullptr);
        for (unsigned j = 0; j < 3; ++j) {
            const uint32_t target = k + Hop;
            const bool missed = late && j == 2 && target == skip;
            const uint32_t fetched = missed ? target * BlockWords - GuardWords : written + 8;
            assert(Ring::safe(target, fetched) == !missed);
            if (!missed)
                lane[j].write(target, tx[j]);
        }
    }
    assert(positions == 65535 && !a.rejects && !b.rejects && !c.rejects);
    for (unsigned j = 0; j < 3; ++j) {
        const auto expected = late && j == 2 ? 1u : 0u;
        for (auto *stats : {a.report, b.report, c.report}) {
            if (stats[j].bad != expected)
                std::fprintf(stderr, "lane %u bad=%u first=%u reason=%u\n", j, stats[j].bad,
                             stats[j].firstBad, unsigned(stats[j].why));
            assert(stats[j].good == total - expected && stats[j].bad == expected);
            if (expected)
                assert(stats[j].firstBad == skip);
            assert(stats[j].digest == a.report[j].digest);
        }
    }
    assert(d.report[0].good == total && !d.report[0].bad &&
           d.report[0].digest == a.report[0].digest);
    std::printf("run=%u blocks=%u frames/lane=%u positions=16 ABC=%08x/%08x/%08x D=A C-late=%u\n",
                run, total, total * Frames, a.report[0].digest, a.report[1].digest,
                a.report[2].digest, late);
}
} // namespace

int main(int argc, char **argv) {
    auto blocks = argc > 1 ? uint32_t(std::atoi(argv[1])) : MaxBlocks;
    assert(blocks >= 32 && blocks <= MaxBlocks);
    for (unsigned k = 0; k < 32; ++k) {
        const auto target = k + Hop, first = target * BlockWords;
        assert(Ring::safe(target, first - GuardWords - 1) &&
               !Ring::safe(target, first - GuardWords));
        assert(!Ring::safe(target, first + 1));
        assert(!Ring::stale(k, k * BlockWords + Ring::Size - GuardWords));
        assert(Ring::stale(k, k * BlockWords + Ring::Size - GuardWords + 1));
    }
    Timing t{};
    t.observe(0, 0, 750);
    t.observe(96, 2, 750);
    t.observe(0, 1, 751);
    assert(t.overTarget == 1 && t.misses == 1 && t.maxAge == 1000 && t.maxSkew == 2);
    if (argc == 3) {
        // Score the numbered take from a physical panel log.
        take(uint32_t(std::strtoul(argv[2], nullptr, 10)), blocks, false);
        return 0;
    }
    take(101, blocks, false);
    take(102, 64, true);
    take(103, 64, false);
}
