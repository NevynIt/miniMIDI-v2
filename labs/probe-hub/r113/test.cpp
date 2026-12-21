#include "model.hpp"

using namespace model;
constexpr View playing{Mode::Show, Bank::Flash, Panel::Off, Delta::Link, 1, 120, 83, 8};
constexpr View mixed{Mode::Play, Bank::SD, Panel::Sim, Delta::Lost, 6, 98, 61, 4};
constexpr View panic{Mode::Panic};

static void timing() {
    Device d;
    auto &bus = d.bus;
    uint64_t first = 0;
    for (unsigned t = 0; t < 1000000; t += 100) {
        d.poll(t, playing);
        if (d.screen.settled() && !first)
            first = t;
    }
    d.matches(playing);
    assert(first < 170000 && bus.maxFIFO == 16 && bus.transfers == 83 && d.screen.frames == 1);
    std::printf("First visible %llu us, %u transfers, %llu us wire. Static next 800 ms 0 writes.\n",
                (unsigned long long)first, bus.transfers, (unsigned long long)bus.wire);
    for (unsigned t = 1000000; t < 1200000; t += 100)
        d.poll(t, mixed);
    d.matches(mixed);
    auto initial = bus.transfers;
    View newLevel = mixed;
    newLevel.master = 120;
    for (unsigned t = 1200000; t < 1400000; t += 100)
        d.poll(t, newLevel);
    d.matches(newLevel);
    assert(bus.transfers - initial == 20);
    for (unsigned t = 1400000; t < 1450000; t += 100)
        d.poll(t, playing, false);
    assert(!bus.lit && d.screen.asleep() && !bus.busy && bus.releases == 1);
    for (unsigned t = 1450000; t < 1700000; t += 100)
        d.poll(t, panic);
    d.matches(panic);
    // Test a fast-changing UI for 10 s across a 32-bit microsecond wrap.
    Device storm;
    constexpr uint64_t start = 0xffff0000u;
    for (unsigned t = 0; t < 10000000; t += 100)
        storm.poll(start + t, ((t / 200000) ^ (t / 5000)) % 2 ? playing : mixed);
    assert(storm.screen.frames == 50 && !storm.screen.faults);
    assert(storm.bus.transfers <= 5000 && storm.bus.wire < 7800000);
    std::printf("10 s churn: %u frames, %u transfers, %llu us wire. Level-only 20 writes.\n",
                storm.screen.frames, storm.bus.transfers, (unsigned long long)storm.bus.wire);
}

static void priority() {
    unsigned hidden = 0, shown = 0, count = 0;
    for (unsigned offset = 0; offset <= 200000; offset += 100) {
        Device d;
        const unsigned cut = 200000 + offset;
        unsigned off = 0, on = 0;
        for (unsigned t = 0; t < cut + 200000; t += 100) {
            d.poll(t, t < 200000 ? playing : t < cut ? mixed : panic);
            if (t >= cut) {
                if (!d.bus.lit && !off)
                    off = t;
                if (off && d.screen.settled() && !on)
                    on = t;
            }
        }
        d.matches(panic);
        assert(off >= cut && on > off);
        hidden = std::max(hidden, off - cut);
        shown = std::max(shown, on - cut);
        ++count;
        // Resume from the authoritative player state, including partial updates.
        for (unsigned t = cut + 200000; t < cut + 400000; t += 100)
            d.poll(t, playing);
        d.matches(playing);
    }
    assert(hidden <= 2500 && shown <= 170000);
    std::printf("Panic at %u poll phases: stale hidden within %u us, banner within %u us.\n", count, hidden,
                shown);
}
// An occasionally busy foreground can miss many nominal 100 us polls. It
// must never catch up by draining a burst of writes in a single call.
static void sparse() {
    Device d;
    constexpr unsigned gaps[] = {100, 300, 2400, 1300, 700};
    constexpr unsigned cut = 520000;
    unsigned hidden = 0, visible = 0;
    for (unsigned t = 0, i = 0; t < 1000000; t += gaps[i++ % 5]) {
        d.poll(t, t < cut ? playing : panic);
        if (t >= cut && !d.bus.lit && !hidden)
            hidden = t;
        if (hidden && d.screen.settled() && !visible)
            visible = t;
    }
    d.matches(panic);
    assert(hidden >= cut && visible > hidden && visible - cut < 400000);
    assert(d.screen.frames == 2 && !d.screen.faults);
    std::printf("Sparse polls up to 2400 us apart: blank after %u us, banner after %u us.\n",
                hidden - cut, visible - cut);
}

static void powerCycle() {
    Device d;
    // Rapid cancellation during setup, data, shutdown and subsequent reset.
    for (unsigned t = 0; t < 1000000; t += 100)
        d.poll(t, playing, (t / 700) % 2);
    assert(d.bus.transfers <= 500 && !d.screen.faults);
    for (unsigned t = 1000000; t < 1210000; t += 100)
        d.poll(t, panic);
    d.matches(panic);
    for (unsigned t = 1210000; t < 1220000; t += 100)
        d.poll(t, panic, false);
    assert(d.screen.asleep() && !d.bus.lit && !d.bus.busy);
}

static void faults() {
    for (auto f : {Wire::Absent, Wire::Stuck, Wire::ResetStuck, Wire::Full}) {
        Device d;
        d.bus.fault = f;
        const uint64_t start = 0xfffff900u;
        uint64_t detected = 0;
        for (unsigned t = 0; t < 10000000; t += 100) {
            d.poll(start + t, playing);
            if (!detected && d.screen.retrying())
                detected = t;
        }
        assert(detected && detected <= 4300 && d.screen.faults == 5 && d.bus.releases == 5);
        assert(d.bus.transfers <= 5 && !d.bus.busy && !d.screen.frames);
        assert(d.screen.timeouts == ((f == Wire::Stuck || f == Wire::ResetStuck) ? 5u : 0u));
        d.bus.fault = Wire::None;
        for (unsigned t = 10000000; t < 12400000; t += 100)
            d.poll(start + t, panic);
        d.matches(panic);
        std::printf("%s: first fault %llu us, 5 releases in 10 s, reattached in Panic.\n",
                    f == Wire::Absent       ? "NACK"
                    : f == Wire::Stuck      ? "No STOP"
                    : f == Wire::ResetStuck ? "Reset stuck"
                                            : "FIFO refused",
                    (unsigned long long)detected);
    }
    // A disconnected screen can keep stale pixels. Firmware must forget its
    // partial image and send all eight pages when the device responds again.
    Device d;
    for (unsigned t = 0; t < 600000; t += 100) {
        if (t == 230000)
            d.bus.fault = Wire::Stuck;
        d.poll(t, t < 200000 ? playing : t < 240000 ? mixed : panic);
    }
    assert(d.screen.retrying() && d.screen.timeouts == 1 && d.bus.lit);
    d.bus.fault = Wire::None;
    for (unsigned t = 600000; t < 2600000; t += 100)
        d.poll(t, panic);
    d.matches(panic);
    puts("Mid-page stall and reconnect: full repaint, stale pixels possible while disconnected.");
}
int main() {
    static_assert(sizeof(Screen) <= 256);
    timing();
    priority();
    sparse();
    powerCycle();
    faults();
    std::printf("Screen object %zu bytes. No screen framebuffer on target.\n", sizeof(Screen));
}
