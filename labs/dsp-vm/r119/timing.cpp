// Host distributions for comparing loads. No cycle or deadline inference.
#include "concert.hpp"
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdio>
using namespace r119;
using Clock = std::chrono::steady_clock;
static Concert band;
struct Timer {
    static constexpr unsigned n = blocks;
    long long ns[n]{};
    unsigned at = 0;
    template <class F> void run(F call) {
        auto start = Clock::now();
        call();
        ns[at++] = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
    }
    void report(const char *label) {
        assert(at == n);
        auto worst = std::max_element(ns, ns + n) - ns;
        std::sort(ns, ns + n);
        printf("%s,%u,%lld,%lld,%lld,%td\n", label, n, ns[n / 2], ns[99 * n / 100], ns[n - 1], worst);
        at = 0;
    }
};
static Timer a, b, c;
int main() {
    puts("host_only,blocks,median_ns,p99_ns,max_ns,max_block");
    band.begin();
    for (unsigned k = 0; k < startBlock + blocks; k++) {
        for (unsigned i = 0; i < 3; i++)
            band.lines[i].read(k, band.rx[i]);
        auto call = [&](auto &station, Timer &t, unsigned n) {
            auto step = [&] { station.step(k, band.rx, band.rx + 1, band.rx + 2, band.tx + n); };
            if (k < startBlock)
                step();
            else
                t.run(step);
        };
        call(band.a, a, 0);
        call(band.b, b, 1);
        call(band.c, c, 2);
        for (unsigned i = 0; i < 3; i++)
            band.lines[i].write(k + Hop, band.tx[i]);
    }
    assert(!band.a.rejects && !band.b.rejects && !band.c.rejects);
    a.report("A_step");
    b.report("B_step");
    c.report("C_step");
    Bravo voice;
    Charlie echo;
    echo.setRoom(1);
    uint32_t verify = 0;
    for (unsigned k = 0; k < blocks; k++) {
        Work work{k, k + 3, {}, {}, true, true};
        for (unsigned i = 0; i < 4; i++) {
            // 4 releases and 4 simultaneous full velocity retriggers.
            for (auto op : {0x80, 0x90})
                assert(work.notes.append({0, 2, 1, 3, uint8_t(op), uint8_t(60 + 3 * i), 127}));
        }
        Stereo s;
        b.run([&] { assert(voice.process48(work, s)); });
        assert(voice.active() == 4 && !voice.steals);
        work.send = s;
        c.run([&] { assert(echo.process48(work, s)); });
        for (auto x : s.pcm)
            verify += uint16_t(x);
    }
    assert(voice.strikes == blocks * 4 && verify);
    b.report("B_4_keys_8_events_DSP_only");
    c.report("C_long_DSP_only");
}
