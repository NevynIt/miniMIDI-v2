#pragma once
#include "mini/cues.hpp"
#include "grooves.hpp"

// The original Glass, Train and Ferry sketches supplied the notes, gates and
// route groups. Each cover now has editable SQP1 rows and an R04 cue track.
// Keep the sorted indexes in flash. No second clock or 10 KiB RAM cue copy.
namespace studio::scorebook {
using namespace mini;
using K = CueKind;
constexpr Id sceneId = 0xf0000071u;
struct Chord {
    int key, minor, accent;
};
constexpr Chord glass[] = {{48, 0, 105}, {45, 1, 94}, {41, 0, 109}, {43, 0, 91},
                           {48, 1, 103}, {51, 0, 90}, {46, 0, 106}, {43, 1, 98}};
constexpr Cue orbit[] = {
#include "cues.inc"
};

constexpr CueTrack arrangement(unsigned set) {
    CueTrack track;
    if (track.span((set == 2 ? 16 : 8) * bar, true).status != Status::Applied)
        __builtin_trap();
    auto add = [&](Cue c) {
        if (track.add(c).status != Status::Applied)
            __builtin_trap();
    };
    if (set == 0) {
        // First Light. The single sweep fans out to three destinations.
        add({0, K::Parameter, 1, -4000, 4 * bar, 4000, 32});
        add({4 * bar + 2 * step, K::Parameter, 1, 3750, 4 * bar - 4 * step, -4000, 30});
    } else if (set == 1) {
        for (int i = 0; i < 8; i++) {
            add({i * bar, K::Parameter, 4, glass[i].minor * 127});
            if (i == 0 || i == 4)
                add({i * bar + 4 * step, K::Parameter, 4, 127 - glass[i].minor * 127});
        }
    } else if (set == 2) {
        // Book the following downbeat. 3 and 4 are the two subsets of A.
        constexpr int scenes[] = {3, -1, 0, -1, 1, -1, -1, 2, 4, -1, 1, -1, 0, -1, 1, 2};
        for (int i = 0; i < 16; i++)
            if (scenes[(i + 1) % 16] >= 0)
                add({i * bar, K::Parameter, 3, scenes[(i + 1) % 16]});
    } else if (set == 3) {
        constexpr int inserts[] = {1, 5, 1, 2};
        for (int i = 0; i < 4; i++) {
            add({2 * i * bar, K::Effect, 1, inserts[i]});
            add({2 * i * bar, K::Routes, 1, i});
        }
    } else if (set == 4) {
        constexpr int scenes[] = {0, 1, 1, 2, 2, 1, 0, 0};
        for (int i = 0; i < 8; i++) {
            add({i * bar, K::Instrument, 1, i / 2});
            add({i * bar, K::Instrument, 2, 3 - i / 2});
            add({i * bar, K::Parameter, 3, scenes[i]});
            add({i * bar, K::Parameter, 6, 32, 14 * step, 116, 7});
        }
    } else {
        for (auto c : orbit)
            add(c);
    }
    return track;
}
inline constexpr CueTrack scores[] = {arrangement(0), arrangement(1), arrangement(2),
                                      arrangement(3), arrangement(4), arrangement(5)};
static_assert(std::size(orbit) == 72);

// One job per cover builds note data once. Recall uses the edited SQP1
// directly. A scene may leave a long melody running across short drum loops.
inline bool notes(Sequencer& s, unsigned set, const uint8_t* roots) {
    if (set == 0 || set == 2)
        return !s.stats().overflow;
    bool ok = true;
    auto put = [&](int tr, int at, Tick gate, int key, int vel, int ch = 0) {
        if (!s.add({tr, 0}, {at * step, gate, Midi::note(key, vel, ch)}))
            ok = false;
    };
    auto span = [&](int tr) {
        if (!s.pattern({tr, 0}, {8 * bar}))
            ok = false;
    };
    if (set == 1) {
        s.tempo(117188);
        span(0);
        for (int i = 0; i < 8; i++) {
            auto b = glass[i];
            put(0, i * 16, 6 * step, b.key, b.accent);
            put(0, i * 16 + 2, step, b.key + 7, 68);
            put(0, i * 16 + 7, step, b.key + 12, 63);
            put(0, i * 16 + 9, 2 * step, b.key, 83);
            put(0, i * 16 + 12, 2 * step, b.key + (i % 2 ? 7 : 12), 75);
        }
    } else if (set == 3) {
        s.tempo(120000);
        for (int tr = 0; tr < 3; tr++)
            span(tr);
        constexpr int chords[][6] = {{38, 62, 65, 69, 72, 76},
                                     {34, 58, 62, 65, 69, 72},
                                     {41, 60, 64, 65, 69, 72},
                                     {36, 60, 64, 67, 72, 74}};
        constexpr int call[] = {1, 0, 3, 0, 0, 4, 0, 5, 0, 0, 3, 0, 2, 0, 0, 0};
        constexpr int reply[] = {0, 0, 0, 0, 1, 0, 2, 0, 3, 0, 0, 0, 0, 1, 0, 2};
        constexpr int bass[] = {0, -1, -1, 0, -1, -1, 12, -1, 0, -1, -1, 7, -1, -1, 12, -1};
        constexpr Tick gate = step * 3 / 4;
        for (int at = 0; at < 128; at++) {
            int i = at % 16;
            auto& c = chords[(at / 16) % 4];
            if (call[i]) {
                int v = i % 4 ? 81 : 98;
                put(0, at, gate, c[call[i]], v);
                if (at / 32 == 2)
                    put(0, at, gate, c[call[i]] + 7, v);
            }
            if (reply[i])
                put(1, at, gate, c[reply[i]] - 12, i % 4 ? 69 : 88, 1);
            if (bass[i] >= 0)
                put(2, at, gate, c[0] + bass[i], i ? 80 : 102, 2);
            if (at >= 16)
                continue;
            if (i == 0 || i == 6 || i == 8 || i == 11)
                put(3, i, gate, 36, i == 6 ? 73 : 107, 9);
            if (i == 4 || i == 12)
                put(3, i, gate, 38, 86, 9);
            if (!(i & 1) || i == 15)
                put(3, i, gate, 42, i % 4 == 2 ? 84 : 52, 9);
        }
    } else if (set == 4) {
        for (int tr = 4; tr < 8; tr++) {
            for (int j = 0; j < slots; j++)
                s.clear({tr, j});
            s.mix(tr, {});
        }
        for (int j = 0; j < slots; j++) {
            auto scene = s.scene(j);
            for (int tr = 4; tr < 8; tr++)
                scene.slots[tr] = keep;
            s.scene(j, scene);
        }
        s.tempo(98000);
        span(4);
        span(5);
        constexpr int tune[] = {0, 7, 12, 3, 7, 14, 12, 7};
        for (int i = 0; i < 8; i++) {
            int root = roots[i], third = root == 50 ? 3 : 4;
            put(5, 16 * i, bar, root - 12, 80);
            put(5, 16 * i, bar, root + third, 59);
            for (int j = 0; j < 8; j++)
                put(4, 16 * i + 2 * j, step, root + 12 + (j == 3 ? third : tune[j]), j % 4 ? 72 : 98);
        }
    }
    return ok && !s.stats().overflow;
}
} // namespace studio::scorebook
