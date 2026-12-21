// A fixed quartet within the APC mixer. The three arrays for Main, Print and
// FX send are separate caller-owned buffers. Audio is interleaved stereo PCM16.
#pragma once
#include "rack.hpp"
namespace r117 {
constexpr u32 hop = 3;
struct Time {
    u32 run, block, panicEpoch;
};
struct Stem {
    const int16_t *pcm = nullptr; // null for invalid checksum, pair or job
    u8 who = 0;
    u32 boot = 0, revision = 0, run = 0, block = 0, origin = 0, panicEpoch = 0;
};
struct Mix {
    u8 heard = 0, missing = 0;
    u16 mainClips = 0, printClips = 0;
};
inline bool accept(const State &s, Time t, const Stem &v, u8 who) {
    // D is a checked answer rendered locally. B/C are actual k+3 returns.
    const u32 delay = who == D ? 0 : hop;
    return (who == B || who == C || who == D) && (s.eligible & who) && v.pcm && v.who == who && v.run &&
           v.run == t.run && v.boot == s.boot.id[index(who)] && v.revision == s.revision &&
           v.panicEpoch == t.panicEpoch && v.block == t.block && t.block >= delay &&
           v.origin == t.block - delay && v.origin >= s.appliedAt;
}
inline int16_t clip(int value, u16 &count) {
    if (value > 32767) {
        ++count;
        return 32767;
    }
    if (value < -32768) {
        ++count;
        return -32768;
    }
    return int16_t(value);
}
inline int gain(int sample, u8 level) { return sample * level / 127; }
// Print is the independent stereo patch. A unity merge retains headroom
// through the sum, only clipping when converted to PCM16 at the port.
inline void route(u8 mask, int left, int right, int16_t *output, u16 &clips) {
    output[0] = clip(((mask & 1) ? left : 0) + ((mask & 2) ? right : 0), clips);
    output[1] = clip(((mask & 4) ? left : 0) + ((mask & 8) ? right : 0), clips);
}
inline Mix mix48(const Rack &rack, Time t, const int16_t *dry, const Stem &bravo, const Stem &charlie,
                 const Stem &delta, int16_t *main, int16_t *print, int16_t *send) {
    const auto &s = rack.read();
    const auto &p = s.live;
    Mix m{};
    if (rack.muted()) {
        for (unsigned i = 0; i < frames * 2; i++)
            main[i] = print[i] = send[i] = 0;
        return m;
    }
    const bool b = accept(s, t, bravo, B), c = accept(s, t, charlie, C), d = accept(s, t, delta, D);
    m.heard = A | (b ? B : 0) | (c ? C : 0) | (d ? D : 0);
    m.missing = s.live.parts & ~m.heard;
    for (unsigned i = 0; i < frames * 2; i += 2) {
        int wide[2];
        for (unsigned j = 0; j < 2; j++) {
            const unsigned k = i + j;
            send[k] = (s.eligible & C) ? int16_t(gain(dry[k], p.send)) : 0;
            wide[j] = dry[k] + (b ? gain(bravo.pcm[k], p.voice) : 0) + (c ? gain(charlie.pcm[k], p.wet) : 0) +
                      (d ? gain(delta.pcm[k], p.answer) : 0);
            main[k] = clip(wide[j], m.mainClips);
        }
        route(p.lr, wide[0], wide[1], print + i, m.printClips);
    }
    return m;
}
} // namespace r117
