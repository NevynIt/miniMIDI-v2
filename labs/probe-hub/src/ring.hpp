#pragma once
#include <stdint.h>
#include <atomic>

// Exactly one writer and one reader. Index subtraction also works at wrap.
template <unsigned N> struct Ring {
    static_assert(N && (N & (N - 1)) == 0);
    uint8_t bytes[N];
    std::atomic<unsigned> head{0}, tail{0};
    unsigned size() const {
        return head.load(std::memory_order_acquire) - tail.load(std::memory_order_acquire);
    }
    bool put(uint8_t v) {
        const auto h = head.load(std::memory_order_relaxed);
        if (h - tail.load(std::memory_order_acquire) == N)
            return false;
        bytes[h & (N - 1)] = v;
        head.store(h + 1, std::memory_order_release);
        return true;
    }
    bool take(uint8_t &v) {
        const auto t = tail.load(std::memory_order_relaxed);
        if (head.load(std::memory_order_acquire) == t)
            return false;
        v = bytes[t & (N - 1)];
        tail.store(t + 1, std::memory_order_release);
        return true;
    }
    void clear() {
        head.store(0);
        tail.store(0);
    }
};
