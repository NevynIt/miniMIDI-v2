#pragma once
#include <atomic>
#include <cstdint>

// R97. One producer on core 1 and a completion IRQ on the same core.
// The ingress side can cut the pin even while the producer or DMA is stuck.
namespace r97 {
constexpr unsigned Frames = 48;
struct Fold {
    unsigned peak = 0, limited = 0;
};

// 96 interleaved post-master PCM16 values -> 48 PCM16 values. Divide
// toward zero. The ceiling is a symmetric peak in counts, not a gain.
inline Fold fold48(const int16_t *stereo, int16_t *mono, int ceiling) {
    if (ceiling < 0 || ceiling > 32767)
        ceiling = 0;
    Fold report{};
    for (unsigned i = 0; i < Frames; ++i) {
        const int32_t avg = (int32_t(stereo[2 * i]) + stereo[2 * i + 1]) / 2;
        const int32_t magnitude = avg < 0 ? -avg : avg;
        const bool limit = magnitude > ceiling;
        report.limited += limit;
        mono[i] = int16_t(limit ? (avg < 0 ? -ceiling : ceiling) : avg);
        unsigned peak = limit ? ceiling : magnitude;
        if (peak > report.peak)
            report.peak = peak;
    }
    return report;
}

struct Ticket {
    uint32_t epoch;
    bool play = false;
};

struct Stats {
    uint32_t primes = 0, signal = 0, silence = 0, starved = 0, fifoGaps = 0;
    uint32_t rejected = 0, panics = 0, discarded = 0;
};

template <class Port> class Speaker {
    Port &port;
    std::atomic<uint32_t> requested{0};
    uint32_t served = 0;
    Stats totals{};
    // A bank stays owned through DMA completion. Each word supplies both
    // slots. This keeps them paired across FIFO starvation.
    struct Bank {
        uint32_t words[Frames]{};
        bool silent = true;
    };
    Bank banks[2]{};
    uint32_t zero[Frames]{};
    unsigned head = 0, used = 0;
    bool running = false, draining = false, reading = false;

    void gaps() {
        if (port.takeGap())
            ++totals.fifoGaps;
    }

  public:
    explicit Speaker(Port &io) : port(io) {}
    Ticket stamp() const { return {requested.load(std::memory_order_acquire)}; }

    // Before attempting to enqueue. No FIFO, lock, DMA abort, or IRQ needed.
    void panic() {
        port.clamp();
        requested.fetch_add(1, std::memory_order_release);
        // Close a race with a concurrent arm between the pin write and latch.
        port.clamp();
    }

    // Core 1 only from here down. Service before *every* wait, even when
    // disarmed. A true return asks the caller to clear its own musical state.
    bool service() {
        const uint32_t epoch = stamp().epoch;
        if (epoch == served && !draining)
            return false;
        typename Port::Guard guard;
        const bool changed = epoch != served;
        if (changed) {
            totals.panics += epoch - served;
            served = epoch;
            running = reading = false;
            totals.discarded += used;
            head = used = 0;
            if (!draining) {
                port.abort();
                draining = true;
            }
        }
        // Never spin on a wedged transfer. Invalidate the banks immediately,
        // but do not write to DMA-owned storage until the channel is idle.
        if (port.idle()) {
            gaps();
            port.reset();
            for (auto &bank : banks)
                bank = {};
            draining = false;
        }
        return changed;
    }

    bool accepts(Ticket event) const { return event.epoch == served && served == stamp().epoch; }
    bool armed() const { return running && served == stamp().epoch; }
    bool arm(Ticket event) {
        typename Port::Guard guard;
        if (!event.play || !accepts(event) || running || draining)
            return false;
        running = true;
        ++totals.primes;
        port.prime(zero);
        // Only zeros exist while lifting the override. Catch a concurrent
        // Panic even if it arrived while the fresh prime was being installed.
        if (!armed()) {
            port.clamp();
            return false;
        }
        return true;
    }
    bool ready() const {
        typename Port::Guard guard;
        return armed() && used < 2;
    }
    bool push48(const int16_t *mono) {
        typename Port::Guard guard;
        if (!armed() || used == 2) {
            ++totals.rejected;
            return false;
        }
        auto &bank = banks[(head + used) & 1];
        uint32_t any = 0;
        for (unsigned i = 0; i < Frames; ++i) {
            bank.words[i] = uint32_t(uint16_t(mono[i])) << 16;
            any |= bank.words[i];
        }
        bank.silent = any == 0;
        ++used;
        return true;
    }

    // Core 1 DMA completion IRQ, after checking and acknowledging our channel.
    void complete() {
        if (!armed())
            return;
        gaps();
        if (reading) {
            --used;
            head ^= 1;
        }
        reading = used != 0;
        if (!reading) {
            ++totals.starved;
            port.send(zero);
        } else {
            const auto &bank = banks[head];
            if (bank.silent)
                ++totals.silence;
            else
                ++totals.signal;
            port.send(bank.words);
        }
    }
    Stats stats() {
        typename Port::Guard guard;
        gaps();
        return totals;
    }
};

// One per trusted panel session on core 0. Reset on detach. Observe panel
// cable 1 BEFORE queue admission, including Note On with zero velocity.
// The application still owns normal button actions, notes and transport.
struct Buttons {
    bool shift = false, play = false, stop = false;
    template <class Port>
    Ticket observe(Speaker<Port> &speaker, unsigned status, unsigned note, unsigned velocity) {
        Ticket ticket = speaker.stamp();
        status &= 0xf0;
        if (velocity > 127 || (status != 0x80 && status != 0x90))
            return ticket;
        bool down = status == 0x90 && velocity != 0;
        if (note == 98)
            shift = down;
        if (note == 81) {
            if (down && !stop && shift)
                speaker.panic();
            stop = down;
        }
        if (note == 91) {
            ticket.play = down && !play;
            play = down;
        }
        return ticket;
    }
};
} // namespace r97
