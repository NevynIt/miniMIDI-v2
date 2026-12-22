#include "scene.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <chrono>
#include <vector>
namespace {
using namespace r128;
Scene s;
constexpr unsigned On = 12000, Window = 4096, Size = 20016;
struct Strike {
    int16_t mono[Size]{};
    unsigned k = 0, h = 0, edge = 0;
    void play(Mode mode, unsigned key, unsigned velocity, bool blank = false) {
        assert(s.open(true));
        static const uint8_t zero[9000]{};
        if (blank)
            s.stage.sounds[key - 36].pcm = zero;
        s.m.colour.write(preset(mode));
        s.m.song.strip[0].mute = true;
        s.note(2, 62, 85);
        for (unsigned f = 0; f < Size; f += 48) {
            if (f == On)
                s.note(0, key, velocity);
            int16_t block[96];
            s.m.render(block, 48);
            auto &v = s.m.voice[0];
            assert(v.key == 62 && v.tr == 2 && v.src == live::Music::direct + 2 && v.down && v.held);
            assert(v.phase == v.inc * (f + 48) && (f < 240 || (!v.strike && v.level == 8500)));
            for (unsigned j = 0; j < 48; j++)
                mono[f + j] = block[2 * j];
            auto &c = s.m.colour;
            k = std::max(k, unsigned(c.kWet));
            h = std::max(h, unsigned(c.hWet));
            edge = std::max(edge, unsigned(c.edge));
        }
        assert(s.m.attacks.hits[2] == 2 && !s.m.attacks.steals);
    }
    double partial(unsigned n) const {
        constexpr double turn = 6.283185307179586;
        double re = 0, im = 0;
        for (unsigned j = 0; j < Window; j++) {
            const double a = turn * s.m.voice[0].inc * n * j / 4294967296.;
            const double x = mono[On + 96 + j] * (.5 - .5 * cos(turn * j / (Window - 1)));
            re += cos(a) * x;
            im += sin(a) * x;
        }
        return sqrt(re * re + im * im);
    }
    double upper() const { return 20 * log10(std::hypot(partial(5), partial(7)) / partial(1)); }
};
void spectral() {
    auto *out = fopen("build-r128/partials.csv", "w");
    assert(out);
    fprintf(out, "key,velocity,kick_q10,hat_q10,edge_q12,dry_upper_dBc,wet_upper_dBc,first_delta_frame\n");
    for (unsigned key : {36u, 38u}) {
        Strike dry, empty, wrong;
        dry.play(Dry, key, 127);
        empty.play(Both, key, 127, true);
        wrong.play(key == 36 ? Hat : Kick, key, 127);
        assert(!memcmp(dry.mono, empty.mono, sizeof dry.mono) &&
               !memcmp(dry.mono, wrong.mono, sizeof dry.mono));
        unsigned prev = 0;
        for (unsigned v : dynamics) {
            Strike wet;
            wet.play(key == 36 ? Kick : Hat, key, v);
            auto first = std::mismatch(dry.mono, dry.mono + Size, wet.mono).first - dry.mono;
            assert(first > On && first < On + 96 && wet.k + wet.h >= prev);
            assert((key == 36 && !wet.h && wet.k) || (key == 38 && wet.h && !wet.k));
            prev = wet.k + wet.h;
            fprintf(out, "%u,%u,%u,%u,%u,%.3f,%.3f,%td\n", key, v, wet.k, wet.h, wet.edge, dry.upper(),
                    wet.upper(), first);
            if (v == 127)
                assert(key == 36 ? wet.upper() < dry.upper() : wet.upper() > dry.upper());
        }
    }
    assert(!fclose(out));
}
void switching() {
    assert(s.open(false));
    auto &m = s.m;
    auto &c = m.colour;
    m.song.strip[0].mute = true;
    s.chord(true);
    int16_t block[96]{};
    for (unsigned k = 0; k < 1000; k++) {
        if (k == 40)
            c.pad(Kick, 90);
        if (k == 120)
            c.write(0, 127);
        if (k == 180)
            m.enqueue(live::Music::direct + 2, {0, 176, 64, 127});
        if (k == 190)
            s.chord(false);
        if (k == 200)
            c.write(preset(Both));
        if (k == 400)
            c.write(preset(Dry));
        if (k == 500)
            m.enqueue(live::Music::direct + 2, {0, 176, 64, 0});
        if (k % 80 == 30)
            s.note(0, k % 160 == 30 ? 36 : 38, 118, 47);
        m.render(block, 48);
        for (unsigned i = 0; i < 3; i++) {
            auto &v = m.voice[i];
            assert(v.held == (k < 500) && v.down == (k < 190) && v.src == live::Music::direct + 2);
            if (k < 500)
                assert(v.phase == v.inc * (k + 1) * 48);
        }
        if (k == 405)
            assert(!c.engaged() && !c.kWet && !c.hWet);
    }
    c.write(preset(Both));
    s.chord(true);
    s.note(0, 36, 110);
    m.render(block, 48);
    m.detachLayer(live::Music::direct + 2, 0);
    for (auto &v : m.voice)
        assert(!v.held);
    m.quiet();
    m.render(block, 48);
    for (auto x : block)
        assert(!x);
    assert(!m.attacks.active() && !c.kWet && !c.hWet);
    puts("Muted, silent PCM, crossed taps, four velocities, pedal, switch, source loss and quiet passed");
}
void budget() {
    using Clock = std::chrono::steady_clock;
    auto *out = fopen("build-r128/time.csv", "w");
    assert(out);
    fprintf(out, "mode,voices,blocks,median_ns,p99_ns,max_ns,over_1ms,peak,limited,drops\n");
    for (auto mode : {Dry, Kick, Hat, Both})
        for (unsigned n : {3u, 16u}) {
            assert(s.open(true));
            auto &m = s.m;
            m.colour.write(preset(mode));
            std::vector<long long> times;
            times.reserve(20000);
            for (unsigned i = 0; i < n; ++i)
                s.note(2, n == 3 ? 62 + i * 3 + (i == 2) : 40 + i, n == 3 ? 85 : 55);
            unsigned late = 0, peak = 0, limited = 0;
            for (unsigned j = 0; j < 20100; ++j) {
                if (j % 125 == 0) {
                    s.note(0, 36, 127, 7);
                    s.note(0, 38, 127, 47);
                }
                int16_t pcm[96];
                auto a = Clock::now();
                m.render(pcm, 48);
                auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - a).count();
                if (j < 100)
                    continue;
                late += ns > 1000000;
                times.push_back(ns);
                for (auto x : pcm) {
                    auto mag = unsigned(std::abs(int(x)));
                    peak = std::max(peak, mag);
                    limited += mag > 21000;
                    assert(mag < 32767);
                }
            }
            unsigned held = 0;
            for (auto &v : m.voice)
                held += v.held;
            assert(held == n && !m.drops);
            std::sort(times.begin(), times.end());
            fprintf(out, "%u,%u,%zu,%lld,%lld,%lld,%u,%u,%u,%u\n", unsigned(mode), n, times.size(),
                    times[10000], times[19799], times.back(), late, peak, limited, m.drops);
        }
    assert(!fclose(out));
}
} // namespace
void extra() {
    spectral();
    switching();
    budget();
}
