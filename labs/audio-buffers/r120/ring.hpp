#pragma once
#include "wire.hpp"

namespace r120 {
// COUNT is a normal, finite count on both families. 0xffffffff would
// select RP2350 ENDLESS (no decrement). Addresses and counts are distinct.
constexpr uint32_t MaxBlocks = 120000;
constexpr uint32_t Tail = 3;
constexpr uint32_t transfers(uint32_t blocks) { return (blocks + Tail + 1) * BlockWords; }
static_assert(transfers(MaxBlocks) < (1u << 28));
constexpr uint32_t GuardWords = 64; // 8 frames = 166.67 us before first DMA read

struct alignas(8192) Ring {
    static constexpr unsigned Size = 2048, Bits = 13;
    uint32_t words[Size];
    static constexpr unsigned position(uint32_t k) { return (k * BlockWords) & (Size - 1); }
    static constexpr unsigned first(uint32_t k) {
        const unsigned room = Size - position(k);
        return room < BlockWords ? room : BlockWords;
    }
    void write(uint32_t k, const Wire &wire) {
        const unsigned n = first(k);
        std::memcpy(words + position(k), wire.data, n * 4);
        if (n < BlockWords)
            std::memcpy(words, wire.data + n, (BlockWords - n) * 4);
    }
    void read(uint32_t k, Wire &wire) const {
        const unsigned n = first(k);
        std::memcpy(wire.data, words + position(k), n * 4);
        if (n < BlockWords)
            std::memcpy(wire.data + n, words, (BlockWords - n) * 4);
    }
    static constexpr bool safe(uint32_t target, uint32_t fetched) {
        const uint32_t start = target * BlockWords;
        return fetched + GuardWords < start && start + BlockWords <= fetched + Size;
    }
    static constexpr bool stale(uint32_t k, uint32_t written) {
        return written > k * BlockWords + Size - GuardWords;
    }
};
static_assert(sizeof(Ring) == 1u << Ring::Bits);
static_assert((Hop + 1) * BlockWords < Ring::Size);

struct Timing {
    uint32_t blocks = 0, late = 0, flags = 0, maxSkew = 0, maxBacklog = 0, maxCopy = 0;
    uint32_t maxService = 0, maxAge = 0, misses = 0, overTarget = 0, maxPoll = 0;
    uint32_t firstUs = 0, lastUs = 0;
    void observe(uint32_t backlog, uint32_t skew, uint32_t us) {
        const uint32_t age = us + (backlog * 1000u + BlockWords - 1) / BlockWords;
        if (us > maxService)
            maxService = us;
        if (age > maxAge)
            maxAge = age;
        if (skew > maxSkew)
            maxSkew = skew;
        if (backlog > maxBacklog)
            maxBacklog = backlog;
        overTarget += us > 750;
        misses += age >= 1000;
        ++blocks;
    }
};
} // namespace r120
