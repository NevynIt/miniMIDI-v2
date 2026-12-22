#include "live.hpp"
#include "panel.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <utility>

using namespace r97;
using Mono = std::array<int16_t, Frames>;
using Stereo = std::array<int16_t, 2 * Frames>;

// Substitute only the peripheral. Core 1, IRQ, and ingress are driven
// explicitly so even the exact point of a stalled transfer is reproducible.
struct Model {
    struct Guard {
        Guard() { ++depth; }
        ~Guard() { --depth; }
        static inline unsigned depth = 0;
    };
    bool low = true, busy = false, enabled = false, gap = false;
    unsigned resets = 0, aborts = 0, clamps = 0;
    uint32_t fifo = 0, shift = 0;
    const uint32_t *transfer = nullptr;
    void (*duringPrime)(void *) = nullptr;
    void *context = nullptr;
    void clamp() {
        low = true;
        ++clamps;
    }
    void abort() {
        assert(low && Guard::depth);
        ++aborts;
        enabled = false;
        fifo = 0;
        // The hardware can still have an outstanding write.
    }
    bool idle() const { return !busy; }
    bool takeGap() { return std::exchange(gap, false); }
    void reset() {
        assert(Guard::depth && low && idle() && !enabled);
        ++resets;
        fifo = shift = 0;
        transfer = nullptr;
    }
    void prime(const uint32_t *zero) {
        assert(Guard::depth && idle() && low && !enabled && !fifo && !shift && !transfer);
        assert(std::all_of(zero, zero + Frames, [](auto v) { return !v; }));
        if (duringPrime)
            duringPrime(context);
        transfer = zero;
        low = false;
        busy = enabled = true;
    }
    void send(const uint32_t *words) {
        assert(enabled && idle());
        busy = true;
        transfer = words;
    }
    Mono out() const {
        Mono result{};
        if (!low) {
            assert(transfer && enabled);
            for (unsigned i = 0; i < Frames; ++i) {
                assert(!(transfer[i] & 65535));
                result[i] = int16_t(transfer[i] >> 16);
            }
        }
        return result;
    }
    void irq(Speaker<Model> &s) {
        assert(!Guard::depth && busy);
        busy = false;
        s.complete();
    }
};
using Sink = Speaker<Model>;

static void arithmetic() {
    Stereo x{};
    Mono y{};
    for (int l = -32768; l <= 32767; ++l) {
        int r[] = {l, -32768, 32767, 1, -1, 0};
        for (unsigned i = 0; i < Frames; ++i) {
            x[2 * i] = l;
            x[2 * i + 1] = r[i % 6];
        }
        for (int c : {-1, 0, 8, 32767, 32768}) {
            auto result = fold48(x.data(), y.data(), c);
            unsigned limited = 0, peak = 0;
            int lim = c < 0 || c > 32767 ? 0 : c;
            for (unsigned i = 0; i < Frames; ++i) {
                int avg = (l + r[i % 6]) / 2;
                limited += std::abs(avg) > lim;
                assert(y[i] == std::clamp(avg, -lim, lim));
                peak = std::max(peak, unsigned(std::abs(y[i])));
            }
            assert(result.peak == peak && result.limited == limited);
        }
    }
    x.fill(-32768);
    assert(!monitor48(x.data(), y.data(), 0, 8).peak);
    assert(!monitor48(x.data(), y.data(), 32769, 8).peak);
    assert(monitor48(x.data(), y.data(), 8, 8).peak == 8 && y[47] == -8);
    puts("Fold passed 15,728,640 stereo pairs including extremes and invalid bounds");
}

static void banks() {
    Model io;
    Sink s(io);
    Mono zero{}, a{}, b{};
    a[0] = -32768;
    a[47] = 32767;
    b.fill(1234);
    assert(io.low && !s.ready() && !s.armed() && !s.arm(s.stamp()));
    assert(!s.push48(a.data()) && !s.stats().starved);
    assert(s.arm({0, true}) && io.out() == zero && !s.arm({0, true}));
    assert(s.push48(a.data()) && s.push48(zero.data()) && !s.ready());
    assert(!s.push48(b.data()) && s.stats().rejected == 2);
    io.irq(s);
    assert(!s.ready() && io.out() == a);
    io.irq(s);
    assert(s.ready() && io.out() == zero && s.stats().silence == 1);
    assert(s.stats().starved == 0);
    io.irq(s);
    assert(io.out() == zero && s.stats().starved == 1);
    io.gap = true;
    assert(s.push48(b.data()));
    io.irq(s);
    assert(io.out() == b && s.stats().signal == 2 && s.stats().fifoGaps == 1);
    assert(s.stats().fifoGaps == 1 && s.stats().primes == 1);
    s.panic();
    assert(io.low && s.service());
    io.irq(s); // stale completion cannot send
    assert(!s.service() && io.resets == 1 && !io.enabled && !io.busy);
    io.duringPrime = [](void *ptr) { static_cast<Sink *>(ptr)->panic(); };
    io.context = &s;
    assert(!s.arm({1, true}) && io.low && !s.armed());
    s.panic();
    assert(s.service() && s.stats().panics == 3 && io.aborts == 2);
    puts("Startup, ordered banks, intended zero, starvation, FIFO gap, late IRQ and prime race "
         "passed");
}

static void stalled(unsigned offset) {
    Model io;
    Sink s(io);
    live::Panel p;
    p.init();
    Buttons keys;
    auto press = [&](int n, int v = 127) {
        auto ticket = keys.observe(s, 144, n, v);
        return dispatch(s, p, ticket, 1, 144, n, v);
    };
    assert(press(91) && p.m.seq.transport().playing && press(91, 0));
    p.event(0, 144, 62, 107);
    Stereo stereo{};
    p.m.render(stereo.data(), Frames);
    assert(std::any_of(std::begin(p.m.voice), std::end(p.m.voice), [](auto v) { return v.held; }));
    Mono a{}, b{};
    a.fill(-4096);
    b.fill(2048);
    assert(s.push48(a.data()) && s.push48(b.data()));
    io.irq(s);
    assert(!s.ready() && io.out() == a);
    io.fifo = io.shift = io.transfer[offset];

    // Same 128-entry capacity as the pinned player. Observe first even if
    // neither Shift nor Stop will make it into the event queue.
    std::array<Ticket, 128> queue{};
    unsigned count = 0;
    auto enqueue = [&](int n) {
        auto ticket = keys.observe(s, 144, n, 127);
        if (count == queue.size())
            return false;
        queue[count++] = ticket;
        return true;
    };
    while (count < queue.size() - 1)
        assert(enqueue(84));
    assert(enqueue(91) && queue.back().play);
    assert(!enqueue(98) && !io.low && !enqueue(81));
    assert(io.low && io.enabled && io.busy && !io.aborts && io.out() == Mono{});
    assert(!s.armed() && !s.ready());
    const auto *owned = io.transfer;
    poll(s, p);
    assert(io.aborts == 1 && !io.enabled && !io.resets && io.busy);
    assert(s.stats().discarded == 2 && s.stats().panics == 1);
    assert(p.m.panic && !p.m.recording && !p.m.seq.transport().playing);
    for (auto v : p.m.voice)
        assert(!v.held && !v.down && !v.level);
    for (auto old : queue)
        assert(!dispatch(s, p, old, 1, 144, old.play ? 91 : 84, 127));
    assert(!press(91) && !press(91, 0) && !press(81, 0) && !press(98, 0));
    assert(!press(91) && !press(91, 0)); // new edge while DMA still wedged
    for (unsigned i = 0; i < 1000; ++i) {
        poll(s, p);
        assert(io.low && io.busy && !s.ready() && !io.resets);
    }
    assert(io.aborts == 1 && owned[offset] == 0xf0000000u);
    io.fifo = owned[offset]; // late write between the two clears
    io.busy = false;
    poll(s, p);
    assert(io.resets == 1 && !io.fifo && !io.shift && !owned[offset]);
    assert(!press(93) && !press(84) && !press(98) && !press(98, 0));
    assert(!dispatch(s, p, s.stamp(), 0, 144, 62, 100));
    assert(!dispatch(s, p, {1, true}, 2, 144, 91, 100));
    p.m.render(stereo.data(), Frames);
    assert(stereo == Stereo{} && p.m.panic && !p.m.seq.transport().playing);
    assert(io.low && !s.ready() && !s.stats().starved);
    assert(press(91) && !p.m.panic && p.m.seq.transport().playing);
    assert(io.out() == Mono{} && s.stats().primes == 2 && s.ready());
    assert(s.push48(b.data()));
    io.irq(s);
    assert(io.out() == b);
    s.panic();
    io.busy = false;
    poll(s, p);
    assert(io.low && !io.enabled && !io.transfer);
}

// Pin a digital example to the real 48-frame post-effects renderer. These
// are musical samples, never a microphone or a recording of the bench.
constexpr int Duration = 2000;
static std::array<Mono, Duration> bar;

static void performance() {
    live::Panel p;
    p.init();
    p.m.song.tempo = 120;
    p.m.rebuild();
    Buttons keys;
    Model io;
    Sink s(io);
    assert(dispatch(s, p, keys.observe(s, 144, 91, 127), 1, 144, 91, 127));
    assert(dispatch(s, p, keys.observe(s, 128, 91, 0), 1, 128, 91, 0));
    unsigned peak = 0, limited = 0;
    for (int t = 0; t < 16000; ++t) {
        constexpr unsigned notes[] = {62, 65, 69, 72};
        int beat = t % Duration;
        if (beat % 500 == 0 || beat % 500 == 375) {
            bool on = beat % 500 == 0;
            assert(dispatch(s, p, s.stamp(), 0, on ? 144 : 128, notes[beat / 500], on ? 92 : 0));
        }
        Stereo frame{};
        Mono mono{};
        p.m.render(frame.data(), Frames);
        auto fold = monitor48(frame.data(), mono.data(), 32768, 8192);
        peak = std::max(peak, fold.peak);
        limited += fold.limited;
        assert(s.ready() && s.push48(mono.data()));
        io.irq(s);
        assert(io.out() == mono);
        if (t + 1 < Duration)
            bar[t + 1] = mono; // bar[0] is the silent prime
    }
    const auto stats = s.stats();
    assert(p.m.seq.transport().frame == 768000 && !p.m.drops);
    assert(stats.signal + stats.silence == 16000 && !stats.starved && !stats.rejected);
    assert(peak > 1000 && peak <= 8192);
    printf("8 bars at 120 BPM, 768000 frames, peak %u, %u limited, %u signal, %u silent, 0 drops "
           "or missed refills\n",
           peak, limited, stats.signal, stats.silence);
    s.panic();
    io.busy = false;
    poll(s, p);
    assert(io.low && !s.armed());
    auto *pcm = fopen("build/r97/bar.s16le", "wb");
    assert(pcm);
    for (const auto &block : bar)
        for (auto v : block) {
            fputc(uint16_t(v) & 255, pcm);
            fputc(uint16_t(v) >> 8, pcm);
        }
    assert(fclose(pcm) == 0);
}

// Apply identical reference blocks to each sink. Only the producer's
// availability, Panic and explicit Play change. Store the replay as ranges.
static void replay(FILE *file, const char *name, bool mute, bool miss, bool panic) {
    constexpr int start = 640, pause = 840, resume = 1240;
    constexpr Mono zero{};
    Model io;
    Sink s(io);
    assert(s.arm({0, true}));
    uint32_t hash = 0;
    unsigned peak = 0;
    for (int t = 0; t < Duration; ++t) {
        const bool gap = t >= start && t < pause;
        const int index = panic && t >= resume ? t - resume : t;
        if (panic && t == start) {
            assert(!s.ready());
            s.panic();
            assert(io.low && s.service());
        }
        if (panic && t == pause) {
            io.busy = false;
            assert(!s.service());
        }
        if (panic && t == resume)
            assert(s.arm({1, true}));
        if (index && s.armed())
            io.irq(s);
        Mono expected =
            ((mute || miss) && gap) || (panic && t >= start && t < resume) ? zero : bar[index];
        auto out = io.out();
        assert(expected == out);
        for (int16_t sample : out) {
            hash = (hash ^ uint32_t(sample)) * 16777619u;
            peak = std::max(peak, unsigned(std::abs(sample)));
        }
        const bool nextGap = t + 1 >= start && t + 1 < pause;
        if (s.armed() && t + 1 < Duration && !(miss && nextGap))
            assert(s.push48(mute && nextGap ? zero.data() : bar[index + 1].data()));
    }
    auto stats = s.stats();
    assert(stats.primes == (panic ? 2 : 1) && stats.panics == unsigned(panic));
    assert(stats.discarded == (panic ? 2 : 0) && stats.starved == (miss ? pause - start : 0));
    assert(!stats.rejected && !stats.fifoGaps);
    fprintf(file, "%s %d %d %u %u %u %u %u %u %u %u\n", name, start,
            panic ? resume : (mute || miss ? pause : start), stats.primes, stats.signal,
            stats.silence, stats.starved, stats.discarded, stats.panics, peak, hash);
    s.panic();
    io.busy = false;
    assert(s.service() && io.low && !io.enabled);
}

static void scenarios() {
    performance();
    auto *file = fopen("build/r97/runs.txt", "w");
    assert(file);
    replay(file, "band", false, false, false);
    replay(file, "zeros", true, false, false);
    replay(file, "late", false, true, false);
    replay(file, "panic", false, false, true);
    assert(fclose(file) == 0);
}

int main() {
    arithmetic();
    scenarios();
    banks();
    for (unsigned i = 0; i < Frames; ++i)
        stalled(i);
    puts("48/48 stall offsets, 128 full events + both banks, 1,000 busy polls each, Play-only "
         "recovery passed");
}
