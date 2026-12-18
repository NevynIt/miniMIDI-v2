#pragma once
#include <cstdint>
#include <cstring>
#include <algorithm>
namespace mm {
// One producer and one consumer. Publishing the cursor makes the entire block visible.
// Only the reader discards data. Unsigned subtraction tolerates cursor wrap.
template <typename Frame, unsigned N = 1024> struct Ring {
    static_assert(N && !(N & (N - 1)));
    Frame data[N];
    uint32_t head = 0, tail = 0;
    static uint32_t read(const uint32_t& v) { return __atomic_load_n(&v, __ATOMIC_ACQUIRE); }
    static void publish(uint32_t& slot, uint32_t v) { __atomic_store_n(&slot, v, __ATOMIC_RELEASE); }
    uint32_t size() const { return read(head) - read(tail); }
    void discard() { publish(tail, read(head)); }
    bool push(const Frame* src, unsigned count) {
        auto h = read(head);
        if (count > N - (h - read(tail)))
            return false;
        unsigned i = h & (N - 1), first = std::min(count, N - i);
        memcpy(data + i, src, first * sizeof(Frame));
        if (first < count)
            memcpy(data, src + first, (count - first) * sizeof(Frame));
        publish(head, h + count);
        return true;
    }
    bool pop(Frame* dst, unsigned count) {
        auto t = read(tail);
        if (count > read(head) - t)
            return false;
        unsigned i = t & (N - 1), first = std::min(count, N - i);
        memcpy(dst, data + i, first * sizeof(Frame));
        if (first < count)
            memcpy(dst + first, data, (count - first) * sizeof(Frame));
        publish(tail, t + count);
        return true;
    }
};
// Milliframes relative to the Pico timer. No long-running absolute product or
// cumulative rounding, even across a 32-bit timer rollover.
struct Clock {
    uint32_t last = 0;
    int32_t phase = 0;
    bool started = false;
    void advance(uint32_t now) {
        uint32_t elapsed = started ? now - last : 1000;
        last = now;
        started = true;
        phase = std::clamp<int32_t>(phase + 48 * int(std::min<uint32_t>(elapsed, 2000u)), -192000, 192000);
    }
    int capture_count(uint32_t now) {
        advance(now);
        int n = phase > 50500 ? 49 : (phase < 45500 ? 47 : 48);
        phase -= n * 1000;
        return n;
    }
    uint32_t feedback(uint32_t now, int frames) {
        advance(now);
        phase -= frames * 1000;
        // Correct one frame of phase error over ~256 USB frames (16.16).
        return (48 << 16) + std::clamp<int32_t>(phase * 256 / 1000, -32768, 32768);
    }
};
} // namespace mm
