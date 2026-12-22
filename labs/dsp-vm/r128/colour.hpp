// MIT · R128. Native insert on the R99 Reed body. No oscillator, gate,
// sample index, transport or note ownership is advanced by this preset.
#pragma once
#include <cstdint>

namespace r128 {
enum Mode { Dry, Kick, Hat, Both };
struct Depth {
    uint8_t kick, hat;
};
constexpr int bound(int x) { return x < 0 ? 0 : x > 127 ? 127 : x; }
constexpr Depth preset(Mode m, int amount = 112) {
    return {uint8_t((m & Kick) ? bound(amount) : 0), uint8_t((m & Hat) ? bound(amount) : 0)};
}
// Optional compute-only peer. Take the peak energy on versus between beats
// from one complete R126 bar. Return two bounded values, never notes.
inline Depth summary(const uint16_t (&bins)[8]) {
    unsigned level[2]{};
    for (unsigned i = 0; i < 8; i++)
        if (bins[i] > level[i & 1])
            level[i & 1] = bins[i];
    unsigned peak = level[0] > level[1] ? level[0] : level[1];
    if (!peak)
        return {};
    // Compress the ratio of the two peaks so a quieter subdivision can
    // still contribute. This runs once per accepted bar on the peer.
    auto weight = [peak](unsigned x) { return uint8_t(635u * x / (peak + 4u * x)); };
    return {weight(level[0]), weight(level[1])};
}
struct Colour {
    Depth target{};
    // Only ancillary per-voice state. The original filter always advances.
    struct Shape {
        int32_t low;
        uint32_t start;
    };
    Shape part[16]{};
    int kick = 0, hat = 0, edge = 0, previous = 0;
    int kDepth = 0, hDepth = 0, kWet = 0, hWet = 0;
    void write(int a, int b) { target = {uint8_t(bound(a)), uint8_t(bound(b))}; }
    void write(Depth d) { write(d.kick, d.hat); }
    void pad(Mode mode, int velocity) {
        if (velocity > 0)
            write(preset(mode, velocity));
    }
    void clear() {
        auto keep = target;
        *this = {};
        target = keep;
    }
    void strike(unsigned slot, uint32_t frame) { part[slot] = {0, frame}; }
    bool engaged() const { return target.kick || target.hat || kDepth || hDepth; }
    static int abs(int x) { return x < 0 ? -x : x; }
    static int slew(int now, int goal) { return now + (now < goal) - (now > goal); }
    // Fast attack, slower decay to an exact zero, as in R27. Values 0..4096.
    static int follow(int value, int magnitude, unsigned release) {
        const int to = magnitude < 4096 ? magnitude : 4096;
        return to > value ? value + ((to - value + 7) >> 3)
                          : value - ((value + (1 << release) - 1) >> release);
    }
    // Consume only the post-velocity sample taps from this frame. The next
    // frame uses this result, including across a 48-frame boundary.
    void listen(int bass, int metal) {
        kDepth = slew(kDepth, target.kick);
        hDepth = slew(hDepth, target.hat);
        kick = follow(kick, 2 * abs(bass), 13);
        hat = follow(hat, 4 * abs(metal), 12);
        edge = follow(edge, 5 * abs(metal - previous), 11);
        previous = metal;
        kWet = kick * kDepth >> 9;
        hWet = hat * hDepth >> 9;
        if (!engaged())
            kick = hat = edge = previous = 0;
    }
    static int tri(uint32_t p) { return abs(int(p >> 23) - 256) - 128; }
    int body(unsigned slot, uint32_t frame, uint32_t phase, uint32_t inc, int dry) {
        auto &p = part[slot];
        // 24 ms untouched body, 8 ms fade. Sampled breath is always separate.
        const auto age = frame - p.start;
        // A pitch-tracked one-pole filter, roughly one octave above the root.
        int alpha = int((uint64_t(inc) * 12) >> 20);
        alpha = alpha < 16 ? 16 : alpha > 3500 ? 3500 : alpha;
        p.low += ((dry * 256 - p.low) * alpha) >> 12;
        if (age < 1152 || !(kWet | hWet))
            return dry;
        int change = 0;
        if (kWet)
            change = (((p.low * 315) >> 16) - dry) * kWet;
        if (hWet && inc < 0x80000000u / 5) {
            // Texture follows both amplitude and first differences of hat PCM.
            // Suppress a partial whose fundamental would cross Nyquist.
            int mix = edge >> 4;
            int upper = tri(phase * 5u) * (256 - mix);
            if (inc < 0x80000000u / 7)
                upper += tri(phase * 7u) * mix;
            change += ((upper >> 9) - (dry >> 3)) * hWet;
        }
        if (age < 1536)
            change = change * int(age - 1152) / 384;
        return dry + change / 1024;
    }
};
} // namespace r128
