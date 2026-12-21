#pragma once
#include <cstdint>

// R122 host-side score. Call in the R127 Trace constructor before its first note.
// No device or clock access. Frames are local to the sending client.
namespace r125 {
constexpr unsigned phraseFrames = 192000;
struct Strike {
    unsigned frame;
    uint8_t key;
};
constexpr Strike alpha[] = {{24000,62},{54000,65},{72000,69},{120000,62},{150000,65},{168000,62}};
constexpr Strike charlie[] = {{48048,62},{80448,65},{96048,69},{120000,62},{152448,65},{168000,62}};

template<class Trace> bool canon(Trace& t) {
    const auto& take = t.take;
    if (!take.audio() || take.matrix == "onset")
        return false; // Preserve R127 pedal/cut, MIDI-only and click/rim trials.
    const bool a = take.role == 'A';
    const uint8_t velocity = a ? 51 : 101;
    const unsigned gate = a ? 6000 : 3600;
    for (unsigned base = 0; base < unsigned(take.duration()) * 48; base += phraseFrames) {
        for (auto hit : (a ? alpha : charlie)) {
            const unsigned at = base + hit.frame;
            t.notes.push_back({int(at / 48), 144, hit.key, velocity});
            t.notes.push_back({int((at + gate) / 48), 128, hit.key, velocity});
            if (take.muted()) continue; // Audio isolation leaves MIDI bidirectional.
            const unsigned step = hit.key == 62 ? 401 : hit.key == 65 ? 477 : 601;
            for (unsigned i = 0; i < gate; ++i) {
                int tri = int((i * step) & 65535) - 32768;
                if (tri < 0) tri = -tri;
                const int v = (tri - 16384) * int(gate - i) / int(gate * 8);
                t.tx[2 * (at + i)]     = int16_t(a ? v : v / 3);
                t.tx[2 * (at + i) + 1] = int16_t(a ? v / 3 : v);
            }
        }
    }
    if (take.muted()) return true;
    // 32-frame signed identifiers overwrite a fraction of a beat, never the
    // attack. First pair fixes polarity. Each lane carries its own nonce code.
    unsigned rnd = t.seed | 1;
    for (unsigned j = 0; j < unsigned(take.duration() - 2000) / 125; ++j) {
        const unsigned at = 48 * (765 + j * 125 + (a ? 0 : 37));
        t.record(0, 'P', at, j);
        for (unsigned i = 0; i < 32; ++i) {
            rnd = rnd * 1664525u + 1013904223u;
            const int l = i == 0 ? (a ? 1 : -1) : (rnd >> 31 ? 1 : -1);
            const int r = i == 0 ? (a ? -1 : 1) : (rnd & (1u << 30) ? 1 : -1);
            t.tx[2 * (at + i)] = int16_t(l * (a ? 4096 : 3072));
            t.tx[2 * (at + i) + 1] = int16_t(r * (a ? 1024 : 1536));
        }
    }
    return true;
}
} // namespace r125
