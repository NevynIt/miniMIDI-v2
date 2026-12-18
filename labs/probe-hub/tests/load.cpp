// Deterministic byte arrival model. It measures the native C++ path only.
#include "core.hpp"
#include "ring.hpp"
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <vector>

struct Fixture : hub::Device {
    bool pending() const override { return false; }
    void release() override {}
    bool reset(unsigned, bool) override { return true; }
    bool uart(unsigned, bool) override { return true; }
    void resources(char *, size_t) const override {}
    unsigned now() const override { return 0; }
};
using Clock = std::chrono::steady_clock;

template <unsigned N> static void workload(unsigned stall, bool led = false) {
    constexpr unsigned duration = 60, baud = 115200;
    Fixture fixture;
    hub::Hub state(fixture);
    hub::Indicator feedback;
    unsigned updates = 0;
    Ring<N> rx[3], tx[3];
    unsigned drops[3]{}, reads[3]{}, writes[3]{}, timeouts = 0, errors = 0, ticks = 0;
    std::vector<unsigned> latency;
    // At 8N1 a byte takes ten bits. One host service every ms, 128-byte quota.
    for (unsigned ms = 0; ms < duration * 1000; ++ms) {
        const unsigned end = (ms + 1) * uint64_t(baud) / 10000;
        while (ticks < end) {
            for (unsigned i = 0; i < 3; i++) {
                uint8_t c = (ticks + i * 43) & 255;
                if (!rx[i].put(c))
                    ++drops[i];
                if (!tx[i].put(c ^ 0xff))
                    ++errors;
            }
            ++ticks;
        }
        for (unsigned i = 0; i < 3; ++i) {
            uint8_t v;
            for (unsigned j = 0; j < 128 && tx[i].take(v); j++) {
                if (v != uint8_t(~(writes[i] + 43 * i)))
                    ++errors;
                ++writes[i];
            }
            if (i == 2 && ms >= 30000 && ms < 30000 + stall)
                continue;
            for (unsigned j = 0; j < 128 && rx[i].take(v); j++) {
                unsigned expected = reads[i] + i * 43;
                if (i == 2 && reads[i] >= 345600 + N)
                    expected += drops[2];
                if (v != uint8_t(expected))
                    ++errors;
                ++reads[i];
            }
        }
        char text[448];
        if (ms % 100 == 0)
            state.command("SELECT 1", text, sizeof text);
        if (ms % 100 == 50)
            state.command("RELEASE FORCE", text, sizeof text);
        auto begin = Clock::now();
        if (led && feedback.next((ms + 1) * 1000, state.slot, false))
            ++updates;
        state.command(ms % 2 ? "STATUS" : "DIAG 1", text, sizeof text);
        auto ns =
            std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - begin).count();
        latency.push_back(ns);
        if (ns > 50000000)
            ++timeouts;
    }
    std::sort(latency.begin(), latency.end());
    printf("capacity=%u stall_ms=%u rx=%u,%u,%u tx=%u,%u,%u overflow=%u,%u,%u errors=%u "
           "control_ns_p99=%u max=%u over_50ms=%u led_words=%u\n",
           N, stall, reads[0], reads[1], reads[2], writes[0], writes[1], writes[2], drops[0],
           drops[1], drops[2], errors, latency[latency.size() * 99 / 100 - 1], latency.back(),
           timeouts, updates);
    assert(updates == (led ? 1200u : 0u));
    assert(!errors && !drops[0] && !drops[1] && !timeouts);
    for (unsigned i = 0; i < 3; i++)
        assert(writes[i] == 691200 && reads[i] + drops[i] == 691200);
    if (N >= 2048 && stall <= 100)
        assert(!drops[2]);
    if (stall == 500)
        assert(drops[2]);
}
int main() {
    puts("per run: 60 simulated s, three full duplex 115200 baud 8N1, 60000 control commands, 50 "
         "ms CPU budget");
    for (unsigned ms : {0, 100, 500}) {
        workload<256>(ms);
        workload<2048>(ms);
        workload<2048>(ms, true);
        workload<4096>(ms);
    }
}
