#include "deck.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <vector>

using namespace r76;
struct Event {
    unsigned frame, status, a, b, source;
};
struct Score {
    const char *name;
    unsigned length, card, wet;
    std::span<const Event> events;
};
#include "scores.inc"

void start(Deck &d, const Score &s) {
    d.reset();
    assert(d.mount(s.card) == (s.card < 2));
    d.send(Ember, s.wet);
}

void dispatch(Deck &d, std::span<const Event> &list, unsigned t) {
    while (!list.empty() && list.front().frame == t) {
        const auto &e = list.front();
        d.send(e.status, e.a, e.b, e.source);
        list = list.subspan(1);
    }
}

void invariants(Deck &d) {
    d.reset();
    assert(d.mount(Mounted));
    auto key = [&](unsigned x, unsigned source = 1) { d.send(144, 69, x, source); };
    key(93);
    d.choose(Reed);
    key(96);
    d.choose(Halo);
    key(81);
    key(95, 2);
    d.tick();
    assert(d.voices(Soft) == 1 && d.voices(Reed) == 1 && d.voices(Halo) == 2);
    key(0);
    assert(d.keys.voices[0].stage == starter::Voice::Tail);
    key(0);
    d.tick();
    assert(d.voices(Reed) == 0 && d.voices(Halo) == 2);
    d.send(176, 64, 127);
    key(0);
    key(0, 2);
    for (int i = 0; i < 64; i++)
        d.tick();
    assert(d.voices(Halo) == 1);
    d.send(176, 64, 0);
    for (int i = 0; i < 128; i++)
        d.tick();
    assert(!d.player.active() && !d.keys.active() && !d.down);
    key(84);
    d.send(144, 60, 99, 2);
    d.send(176, 120, 0, 1);
    assert(d.player.active() == 1 && d.down == 1);
    d.send(176, 123, 0, 2);
    for (int i = 0; i < 66; i++)
        d.tick();
    assert(!d.player.active() && !d.down);
    d.choose(Reed);
    key(80);
    d.choose(Halo);
    key(92);
    assert(!d.mount(MissingChime) && d.ready == 5 && d.selection == Soft && d.voices(Reed) == 1);
    assert(d.mount(Mounted) && d.selection == Soft);
    d.send(255);
    assert(!d.player.active() && !d.down);
    for (int i = 0; i < 49; i++)
        key(90);
    assert(d.meter.resets == 1 && !d.keys.active() && !d.down);
    d.choose(Reed);
    for (int i = 0; i < 7; i++)
        key(70);
    assert(d.player.active() == 6);
    key(0);
    assert(d.player.active() == 6);
    for (int i = 0; i < 6; i++)
        key(0);
    d.tick();
    assert(!d.player.active() && !d.down);
    auto steals = d.player.stats.steals;
    assert(steals && d.mount(Absent) && d.mount(Mounted));
    assert(d.player.stats.steals == steals);
    // Cold or failed media must leave exactly the built-in response.
    unsigned expected = 0;
    for (unsigned state : {Absent, MissingChime, ChangedChime}) {
        d.reset();
        d.mount(state);
        d.choose(Halo);
        assert(!d.ready && !d.meter.preload && d.selection == Soft);
        key(99);
        d.tick();
        unsigned h = 0;
        for (auto x : d.player.left)
            h = h * 33 + unsigned(x);
        assert(h && (!expected || expected == h));
        expected = h;
    }
}

int main(int argc, char **) {
    static Deck deck;
    invariants(deck);
    auto render = fopen("results/render.csv", "w");
    auto trace = fopen("results/trace.csv", "w");
    auto times = fopen("results/host.csv", "w");
    auto drop = fopen("results/withdraw.csv", "w");
    assert(render && trace && times && drop);
    fprintf(drop, "score,frame,hardStep,rampedStep,unaffectedFrames\n");
    fprintf(render,
            "score,frames,peak,first,last,soft,sampled,together,attacks,steals,cuts,fallbacks,errors,starved,"
            "dropped,clips,sourceCRCBytes,preloadBytes,reads,tailBytes,maxBurst,maxRead,hash\n");
    fprintf(trace, "score,frame,selected,readyMask,soft,reed,halo,pocket,down,errors,cuts,fallbacks\n");
    fprintf(times, "score,iterations,medianNsPer64,p95NsPer64,worstNsPer64\n");
    for (auto &s : scores) {
        start(deck, s);
        char name[64];
        snprintf(name, sizeof name, "%s.pcm", s.name);
        auto file = fopen(name, "wb");
        assert(file);
        unsigned first = none, last = 0, peak = 0, hash = 2166136261u;
        auto list = s.events;
        auto &d = deck;
        auto &m = d.meter;
        unsigned prevError = 0;
        auto is = [&](const char *id) { return !strcmp(s.name, id); };
        static Deck unaffected;
        if (is("chime-lost")) {
            unaffected.reset();
            assert(unaffected.mount(Mounted));
            unaffected.choose(Reed);
            unaffected.send(144, 60, 92);
        }
        int previous = 0;
        unsigned withdrawal = 0, matched = 0, hard = 0, ramp = 0;
        for (unsigned t = 0; t < s.length; t += frames) {
            unsigned before = list.size();
            unsigned cuts = m.cuts;
            dispatch(d, list, t);
            d.tick();
            if (is("chime-lost") && t < 28800) {
                unaffected.tick();
                if (withdrawal) {
                    assert(!memcmp(unaffected.player.left, d.player.left, 128));
                    matched += frames;
                }
            }
            if (m.cuts != cuts) {
                withdrawal = t;
                int baseline = is("chime-lost") ? unaffected.player.left[0] : 0;
                hard = std::abs(previous - baseline);
                ramp = std::abs(previous - int(d.player.left[0]));
                assert(ramp < hard);
            }
            previous = d.player.left[63];
            if (list.size() != before || prevError != m.errors || t + frames == s.length)
                fprintf(trace, "%s,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n", s.name, t, d.selection, d.ready,
                        d.voices(Soft), d.voices(Reed), d.voices(Halo), d.voices(Pocket), d.down, m.errors,
                        m.cuts, m.fallbacks);
            prevError = m.errors;
            if (is("handoff") && t == 40000)
                assert(d.voices(Soft) == 2 && d.voices(Reed) == 2 && d.voices(Halo) == 2);
            if (is("card-out") && t == 90048)
                assert(d.voices(Reed) == 1 && d.voices(Soft) > 0);
            if (is("chime-lost") && t == 28800)
                assert(d.voices(Reed) == 1 && d.voices(Soft) == 1 && d.ready == 5);
            for (unsigned j = 0; j < frames; j++) {
                int x = d.player.left[j];
                assert(x == d.player.right[j]);
                hash = (hash ^ uint16_t(x)) * 16777619u;
                peak = std::max(peak, unsigned(std::abs(x)));
                if (x) {
                    first = std::min(first, t + j);
                    last = t + j;
                }
            }
            assert(fwrite(d.player.left, 2, frames, file) == frames);
        }
        fclose(file);
        if (withdrawal)
            fprintf(drop, "%s,%u,%u,%u,%u\n", s.name, withdrawal, hard, ramp, matched);
        auto &st = d.player.stats;
        unsigned clip = m.clips + st.clipped;
        fprintf(render, "%s,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%08x\n", s.name,
                s.length, peak, first, last, m.softPeak, m.samplePeak, m.combined, m.attacks, st.steals,
                m.cuts, m.fallbacks, m.errors, st.starved, st.dropped, clip, m.verified, m.preload, m.reads,
                m.bytes, m.maxBurst, m.maxRead, hash);
        fflush(render);
        printf("%s · %08x · %u voices · %u clips · %u misses\n", s.name, hash, m.combined, clip, st.starved);
        assert(list.empty() && peak && !d.player.active() && !d.keys.active() && !d.down);
        for (auto x : d.player.left)
            assert(std::abs(x) <= int(s.wet)); // Ember's fixed-point pole can settle at +/-1.
        assert(!st.starved && !st.missing && !st.dropped && !clip && !m.resets);
        assert(m.softPeak <= 8 && m.samplePeak <= 6 && m.maxRead <= 2048 && m.maxBurst <= 12);
        if (is("soft"))
            assert(!m.verified && !m.preload && !m.bytes);
        if (is("night"))
            assert(first == 11530 && m.attacks == 122 && m.combined == 5 && !st.steals && !m.errors);
        if (is("unison"))
            assert(hash == 0xc7f2f80d && peak == 16312);
        if (is("pressure"))
            assert(m.combined == 14 && st.steals >= 3);
        if (is("chime-lost"))
            assert(m.errors == 1 && m.cuts == 1 && m.fallbacks == 2 && d.ready == 7);
        if (is("card-out"))
            assert(m.cuts == 1 && m.fallbacks == 2 && d.ready == 7);
        if (argc > 1 || is("card-out") || m.errors)
            continue;
        using Clock = std::chrono::steady_clock;
        std::vector<unsigned> costs;
        for (int pass = 0; pass < 15; ++pass) {
            start(d, s);
            auto todo = s.events;
            for (unsigned t = 0; t < s.length; t += frames) {
                auto a = Clock::now();
                dispatch(d, todo, t);
                d.tick();
                auto b = Clock::now();
                if (d.player.active() || d.keys.active())
                    costs.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(b - a).count());
            }
        }
        std::sort(costs.begin(), costs.end());
        auto n = costs.size();
        fprintf(times, "%s,%zu,%u,%u,%u\n", s.name, n, costs[n / 2], costs[(95 * n) / 100], costs.back());
    }
    fclose(times);
    fclose(render);
    fclose(trace);
    fclose(drop);
}
