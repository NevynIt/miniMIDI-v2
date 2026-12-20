#pragma once
#include <stdint.h>

// All grants here are hypothetical. This model never drives a pin.
namespace r70 {
constexpr unsigned frameBits = 256, block = 32, rate = 48000, lanes = 4;
constexpr unsigned minOf(unsigned a, unsigned b) {
    return a < b ? a : b;
}
constexpr unsigned up(unsigned n, unsigned d) {
    return (n + d - 1) / d;
}
constexpr unsigned heights[] = {0x70, 0x71, 0x73, 0x77};

// Flat Base. One selected root, one height switch, one register write and
// pointer/readback, close both. Only serialized bytes including ACK at 100 kHz.
constexpr unsigned transactionClocks = 9 * (2 + 2 + 3 + 4 + 2 + 2);
constexpr unsigned transactionUs = transactionClocks * 10;
constexpr unsigned quietFrames(unsigned transactions) {
    return block * up(transactionUs * transactions * 48, 1000 * block);
}

enum Layout : unsigned { Dense, Status, Message, Numbered, Dedicated };
struct Lane {
    unsigned guard, layout;
    // With dedicated D0, return lanes wait through the number and one word.
    constexpr bool numbered() const { return layout >= Numbered; }
    constexpr unsigned base() const { return layout >= Message ? 64 : 48; }
    constexpr unsigned worker() const { return 32 + 16 * minOf(layout, Message); }
    constexpr unsigned prefix() const { return base() + (numbered() ? 0 : guard); }
    constexpr unsigned gap() const { return layout == Dedicated ? 0 : guard; }
    constexpr unsigned count() const {
        return layout == Dedicated ? 1 : (frameBits - prefix()) / (worker() + gap());
    }
    constexpr unsigned used(unsigned n) const { return prefix() + n * (worker() + gap()); }
    // D0 alternative: exact number, two auxiliary cells and three stereo
    // PCM+message pairs. Eight auxiliary cells total per frame.
    constexpr unsigned downWords() const { return numbered() ? 8 : (base() - 32) / 16; }
    constexpr unsigned grants() const { return downWords() * block / 8 - 1; }
    constexpr unsigned ackPackets() const { return minOf(layout, Message) * block / 8; }
};
struct Range {
    unsigned lo, hi;
    constexpr Range operator+(Range b) const { return {lo + b.lo, hi + b.hi}; }
    constexpr Range operator*(unsigned n) const { return {lo * n, hi * n}; }
};
struct Stack {
    unsigned workers, codecs, guard, layout;
    constexpr bool valid() const {
        return workers <= 16 && codecs <= 16 && workers + codecs <= 16 &&
               (guard == 0 || guard == 1 || guard == 8 || guard == 16 || guard == 24 || guard == 32) &&
               layout <= Dedicated;
    }
    constexpr Lane lane() const { return {guard, layout}; }
    constexpr unsigned returns(unsigned wires = lanes) const {
        if (!wires)
            return 0;
        return minOf(workers, (wires - lane().numbered()) * lane().count());
    }
    constexpr unsigned senders(unsigned i) const {
        unsigned first = lane().numbered();
        return i >= first && i < lanes ? (returns() + lanes - 1 - i) / (lanes - first) : 0;
    }
    constexpr unsigned inputs() const { return minOf(returns(), lanes - lane().numbered()); }
    // R22 requested 12 voices x two 16-bit cells per worker every block.
    // Reserve eight control words first, without counting them again as grants.
    constexpr unsigned gateReturns(bool usePCM = false) const {
        unsigned words = block * (lane().downWords() + (usePCM ? (lane().numbered() ? 6 : 2) : 0));
        return minOf(returns(), (lane().numbered() ? 1 : lanes) * ((words - 8) / 24));
    }
    constexpr unsigned pairs() const { return minOf(codecs, frameBits / (32 + guard)); }
    constexpr unsigned feeds() const { return minOf(8, codecs); } // playback only
    constexpr unsigned ackUs() const { return layout == Dense ? transactionUs * returns() : 0; }
    constexpr unsigned bufferBytes() const {
        // Full-lane double buffers. Dedicated D0 sends only, its peers only return.
        auto dma = inputs() && lane().numbered() ? inputs() + 1 : 2 * inputs();
        return (dma + 2 * (pairs() != 0)) * 2 * block * (frameBits / 8);
    }
    // Sensitivity ranges only. Count every fitted module even at zero leases.
    constexpr Range startupMA() const {
        return Range{150, 400} + Range{60, 220} * workers + Range{40, 160} * codecs;
    }
    constexpr Range runningMA(unsigned active) const {
        return Range{100, 250} + Range{30, 65} * workers + Range{15, 45} * codecs +
               Range{20, 55} * returns() + Range{10, 35} * minOf(active, pairs());
    }
    constexpr Range fsPF() const { return Range{10, 40} + Range{4, 12} * (workers + codecs); }
    constexpr Range clockPF() const { return Range{10, 40} + Range{4, 12} * workers + Range{5, 18} * codecs; }
};

enum Phase : unsigned { Ready, Waiting, Quiet, Held };
enum Result : unsigned { Ok, Full, Invalid, Busy, Stale, Blocked };

// IDs 1..16 are stable inventory positions. Zero means no writer. A single
// pending switch keeps the failure and reservation rules explicit.
struct Patch {
    Stack stack{};
    uint8_t owner[8]{};
    unsigned serial{}, index{}, next{};
    Phase phase{Ready};

    bool reset(Stack config) {
        if (!config.valid() || serial == UINT32_MAX)
            return false;
        *this = Patch{config, {}, serial + 1};
        return true;
    }
    unsigned find(unsigned id) const {
        for (unsigned i = 0; i < stack.pairs(); ++i)
            if (owner[i] == id)
                return i;
        return 8;
    }
    unsigned active() const {
        unsigned n = 0;
        for (auto v : owner)
            n += (v != 0);
        return n;
    }
    // A fresh unused slot starts with the simulated commissioning proof.
    Result select(unsigned id, unsigned replace = 0) {
        if (phase != Ready)
            return Busy;
        if ((!id && !replace) || id > stack.codecs || (id && find(id) != 8))
            return Invalid;
        unsigned i = find(replace);
        if (i == 8)
            return replace ? Invalid : Full;
        if (!replace) {
            owner[i] = uint8_t(id);
            return Ok;
        }
        if (serial == UINT32_MAX)
            return Blocked;
        ++serial;
        index = i;
        next = id;
        phase = Waiting;
        return Ok;
    }
    Result released(unsigned ticket, bool oldConfirmedOff) {
        if (phase != Waiting || ticket != serial)
            return Stale;
        if (!oldConfirmedOff) {
            phase = Held;
            return Blocked; // keep the last grant reserved, output state unknown
        }
        owner[index] = 0;
        phase = Quiet;
        return Ok;
    }
    Result arm(unsigned ticket, bool verified, unsigned elapsedFrames, unsigned transactions) {
        if (phase != Quiet || ticket != serial)
            return Stale;
        if (!verified) {
            phase = Held;
            return Blocked;
        }
        if (!transactions || transactions > 4 || elapsedFrames < quietFrames(transactions) ||
            elapsedFrames % block)
            return Invalid;
        owner[index] = uint8_t(next);
        phase = Ready;
        return Ok;
    }
};
static_assert(Lane{16, Dense}.used(4) == frameBits && Lane{16, Message}.count() == 2);
static_assert(quietFrames(1) == 96 && quietFrames(4) == 288);
} // namespace r70
