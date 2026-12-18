#include "ferry.hpp"
#include "mixer.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <vector>
#ifdef VERIFY_SOLO
#include "../pico/ferry.hpp"
#endif
namespace {
struct Note {
    unsigned ms, row, pitch, velocity;
    bool operator==(const Note &) const = default;
};
std::vector<Note> notes;
unsigned t, routeEdits, held[6][128], wires[11], output[7], modes[2], amounts[2];
void released() {
    for (auto &row : held)
        for (unsigned count : row)
            assert(!count);
}
} // namespace
namespace studio {
void emit(unsigned row, unsigned status, unsigned key, unsigned velocity) {
    assert(row >= 2 && row <= 5 && key < 128 && velocity < 128);
    assert(status == ((velocity ? 0x90u : 0x80u) | (row == 5 ? 9 : row - 2)));
    if (velocity)
        assert(++held[row][key] == 1);
    else
        assert(held[row][key]-- == 1);
    notes.push_back({t, row, key, velocity});
}
void wire(unsigned row, unsigned mask) {
    released();
    assert(row >= 2 && row <= 5 && mask > 0 && mask <= 4);
    wires[row] = mask;
    ++routeEdits;
}
void audio(unsigned row, unsigned mask) {
    assert(row >= 2 && row <= 6 && mask <= 15);
    if (row >= 5)
        assert(!(mask & 4));
    if (row >= 6)
        assert(!(mask & 8));
    output[row] = mask;
}
void bus(unsigned i, unsigned mode, unsigned level) {
    assert(i < 2 && mode <= 5 && level < 128);
    modes[i] = mode;
    amounts[i] = level;
}
} // namespace studio
namespace {
void score() {
    studio::Ferry f;
    f.start();
    assert(f.automatic() && !f.section() && !f.step());
    for (t = 0; t < 16000; ++t) {
        assert(f.step() == t / 125 && f.section() == t / 4000);
        f.tick(1);
        if (t == 0)
            assert(wires[2] == 1 && wires[3] == 2 && wires[4] == 2 && wires[5] == 4 && output[2] == 5);
        if (t == 4000)
            assert(wires[2] == 2 && wires[3] == 1 && output[5] == 1);
        if (t == 8000)
            assert(output[2] == 4 && !output[4] && modes[0] == 1);
        if (t == 12000)
            assert(output[5] == 9 && output[6] == 2 && modes[1] == 2 && amounts[1]);
    }
    const auto full = notes;
    released();
    assert(f.step() == 0 && f.section() == 0 && full.size() == 536 && routeEdits == 20);
    assert(full.front() == (Note{0, 2, 62, 98}));
#ifdef VERIFY_SOLO
    // Compare every gate against the untouched 48 kHz solo C++ renderer.
    ferry::Rig old;
    assert(old.init());
    ferry::Frame frames[ferry::samples];
    std::vector<Note> reference;
    for (unsigned offset = 0; offset < 768000; offset += 64) {
        assert(old.render(nullptr, frames, nullptr, 0));
        for (unsigned row = 2; row <= 5; ++row) {
            const auto &b = old.engine.block(row);
            for (unsigned n = 0; n < b.count; ++n) {
                auto e = b.events[n];
                unsigned frame = offset + e.offset;
                // The release is emitted in the millisecond ending at 94 ms.
                reference.push_back({frame / 48, row, e.a, e.b});
            }
        }
    }
    assert(reference == full);
    std::puts("PASS 536 routed events match all 8 bars of the solo C++ score");
#endif
    f.start();
    notes.clear();
    for (t = 0; t < 16000;) {
        unsigned n = std::min(16000u - t, 1u + (t * 17u + 9u) % 20);
        f.tick(n);
        t += n;
    }
    assert(notes.size() == full.size());
    for (size_t i = 0; i < full.size(); ++i) {
        assert(notes[i].ms <= full[i].ms && notes[i].ms + 20 > full[i].ms);
        notes[i].ms = full[i].ms;
    }
    assert(notes == full);
    f.tick(12);
    f.scene(2);
    released();
    assert(!f.automatic() && f.section() == 2);
    auto edits = routeEdits;
    f.tick(8100);
    assert(routeEdits == edits && f.section() == 2);
    f.scene(4);
    assert(routeEdits == edits);
    f.start();
    f.tick(1);
    f.lead();
    f.tick(4001);
    assert(!f.automatic() && f.section() == 0 && f.step() == 32);
    f.stop();
    released();
    auto count = notes.size();
    f.stop();
    f.tick(0);
    assert(notes.size() == count);
    f.start();
    f.tick(1);
    f.start();
    released();
    std::puts("PASS tick bursts, stop, restart, scene release, lead, hold and wrap");
}
unsigned order;
int16_t inputs[2][64];
void fx(unsigned index, int16_t *block) {
    assert(index == order++);
    std::copy_n(block, 64, inputs[index]);
    for (unsigned i = 0; i < 64; i++)
        block[i] = int16_t(index ? block[i] / 2 : block[i] / 4);
}
void mixing() {
    int16_t src[5][64]{}, l[64], r[64];
    const int16_t *ptr[5] = {src[0], src[1], src[2], src[3], src[4]};
    uint8_t routes[7] = {1, 2, 4, 8, 3, 9, 2};
    uint32_t strips[7];
    uint16_t peaks[9];
    constexpr uint32_t unity = 100 | (64 << 8);
    std::fill_n(strips, 7, unity);
    auto play = [&](unsigned master = 100) {
        order = 0;
        studio::mixBlock(ptr, l, r, routes, strips, master, peaks, fx);
        assert(order == 2);
    };
    src[0][0] = 200;
    src[1][0] = -600;
    src[2][0] = 8000;
    src[3][0] = 2000;
    src[4][0] = 100;
    src[0][63] = -32768;
    play();
    assert(inputs[0][0] == 8000 && inputs[1][0] == 4000);
    assert(l[0] == 2300 && r[0] == 1500 && l[63] == -32768 && r[63] == 0);
    assert(peaks[0] == 32768 && peaks[5] == 2000 && peaks[6] == 2000 && peaks[7] == 32768 &&
           peaks[8] == 1500);
    strips[5] = 50 | (127 << 8);
    play();
    assert(inputs[1][0] == 3000 && l[0] == 300 && r[0] == 1000);
    strips[5] |= 1 << 16;
    play();
    assert(peaks[5] == 0 && inputs[1][0] == 2000);
    strips[0] = 100;
    strips[1] = 100 | (127 << 8);
    routes[0] = routes[1] = 3;
    routes[2] = routes[3] = routes[4] = 0;
    play();
    assert(l[0] == 200 && r[0] == -600 && peaks[2] == 8000);
    play(0);
    assert(!peaks[7] && !peaks[8] && peaks[0]);
    std::fill_n(strips, 7, unity);
    std::fill_n(routes, 7, 0);
    routes[0] = routes[1] = 3;
    src[0][0] = 31000;
    src[1][0] = 19000;
    play(50);
    assert(l[0] == 25000 && r[0] == 25000);
    play(100);
    assert(l[0] == 32767 && r[0] == 32767);
    std::fill_n(routes, 7, 15);
    std::fill_n(strips, 7, 127 | (64 << 8));
    for (auto &row : src) {
        std::fill_n(row, 32, -32768);
        std::fill_n(row + 32, 32, 32767);
    }
    play(127);
    for (unsigned i = 0; i < 64; i++) {
        assert(l[i] == (i < 32 ? -32768 : 32767) && r[i] == l[i]);
        assert(inputs[0][i] == l[i] && inputs[1][i] == l[i]);
    }
    std::fill_n(routes, 7, 0);
    routes[5] = 4;
    routes[6] = 12;
    play();
    assert(!peaks[7] && !peaks[8] && !peaks[5] && !peaks[6]);
    std::printf("PASS X then Y, levels, pan, mute, headroom, meters, clipping, blocked cycles. Ferry %zu B\n",
                sizeof(studio::Ferry));
}
// A slow scalar reference runs each sample through the graph in topology order.
// It computes gains as integer ratios instead of using the mixer's Q12 helpers.
void randomGraphs() {
    int16_t src[5][64], l[64], r[64], unmeteredL[64], unmeteredR[64];
    const int16_t *ptr[5] = {src[0], src[1], src[2], src[3], src[4]};
    uint8_t routes[7];
    uint32_t strips[7];
    uint16_t peaks[9];
    uint32_t state = 0xff6a233bu;
    auto random = [&] {
        state = state * 1664525u + 1013904223u;
        return state >> 8;
    };
    int worst = 0;
    for (unsigned block = 0; block < 2000; ++block) {
        for (auto &row : src)
            for (auto &sample : row)
                sample = int16_t(random());
        for (unsigned row = 0; row < 7; ++row) {
            routes[row] = random() & 15;
            strips[row] = (random() & 0x7f7f) | ((random() % 8 == 0) ? 65536 : 0);
        }
        int master = random() & 127;
        order = 0;
        studio::mixBlock(ptr, l, r, routes, strips, master, peaks, fx);
        assert(order == 2);
        order = 0;
        studio::mixBlock(ptr, unmeteredL, unmeteredR, routes, strips, master, nullptr, fx);
        assert(order == 2);
        int peakL = 0, peakR = 0;
        for (unsigned i = 0; i < 64; ++i) {
            assert(l[i] == unmeteredL[i] && r[i] == unmeteredR[i]);
            peakL = std::max(peakL, std::abs(int(l[i])));
            peakR = std::max(peakR, std::abs(int(r[i])));
            int sendX = 0, sendY = 0;
            int64_t left = 0, right = 0;
            auto clamp = [](int64_t v) { return int(std::clamp<int64_t>(v, -32768, 32767)); };
            for (unsigned row = 0; row < 7; ++row) {
                int input = row < 5    ? src[row][i]
                            : row == 5 ? clamp(sendX / 100) / 4
                                       : clamp(sendY / 100) / 2;
                if (strips[row] & 65536)
                    continue;
                int post = input * int(strips[row] & 127);
                int pan = (strips[row] >> 8) & 127;
                if (row < 5 && (routes[row] & 4))
                    sendX += post;
                if (row < 6 && (routes[row] & 8))
                    sendY += post;
                if (routes[row] & 1)
                    left += int64_t(post) * std::min(63, 127 - pan);
                if (routes[row] & 2)
                    right += int64_t(post) * std::min(64, pan);
            }
            worst = std::max(worst, std::abs(l[i] - clamp(left * master / 630000)));
            worst = std::max(worst, std::abs(r[i] - clamp(right * master / 640000)));
        }
        assert(peaks[7] == peakL && peaks[8] == peakR);
    }
    std::printf("PASS 2,000 graphs, 256,000 output samples, maximum difference from rational gain %d/32768\n",
                worst);
    assert(worst < 80);
}
} // namespace
int main() {
    score();
    mixing();
    randomGraphs();
}
