#pragma once
#ifndef R127_SIM
#error "Only use the memory peripheral in the desktop driver check"
#endif
#include "bridge.hpp"
#include "ring.hpp"
#include <cassert>
#include <cstdlib>

// A completed R120 snapshot per poll. Exercise the real CDC foreground
// state machine and timing limits without importing SDK IO.
namespace {
using namespace r127;
static uint32_t nowUs;
static uint32_t time_us_32() {
    return nowUs;
}
static unsigned save_and_disable_interrupts() {
    return 0;
}
static void restore_interrupts(unsigned) {}
static void reset_usb_boot(int, int) {
    abort();
}
static void watchdog_reboot(int, int, int) {
    abort();
}
static void tight_loop_contents() {
    abort();
}
template <Role local> struct Bus {
    unsigned state = 0, end = 0;
    Timing timing{};
    Wire pipeline[Hop]{}, incoming{};
#ifdef R143_PAIRED
    bool completed = false;
#else
    BridgePort far{};
#endif
    bool running() const {
        return state == 1;
    }
    void stop() {
        if (running())
            state = 3;
    }
    template <class Prime> bool arm(unsigned length, Prime prime) {
        timing = {};
        for (unsigned j = 0; j < Hop; ++j)
            prime(j, pipeline[j]);
#ifndef R143_PAIRED
        const uint32_t run = pipeline[0].read32(2);
        far.stop();
        assert(far.start(other(local), run, Matrix::Straight));
        far.source.join(nowUs);
#endif
        state = 1;
        end = length;
        return true;
    }
    template <class Callback> void poll(Callback step) {
        const auto k = timing.blocks;
        auto& slot = pipeline[k % Hop];
#ifdef R143_PAIRED
        if (!completed)
            return;
        completed = false;
        if (!k)
            timing.firstUs = nowUs;
        timing.lastUs = nowUs;
        step(k, local == Role::C ? &incoming : nullptr, nullptr, local == Role::A ? &incoming : nullptr,
             &slot);
#else
        Stereo sample{};
        assert(far.decode(k, &slot, sample));
        far.encode(k, incoming, {});
        step(k, &incoming, nullptr, &incoming, &slot);
        nowUs += 1000;
#endif
        if (++timing.blocks == end)
            state = 2;
    }
};
} // namespace
