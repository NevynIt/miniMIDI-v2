#pragma once
#include "service.hpp"
#include "signal.hpp"
#include "fixtures.hpp"
#include <cstdio>
#include <type_traits>

namespace tape {
template <class... Fields> void row(FILE *file, const Fields &...values) {
    auto field = [&](const auto &v) {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_convertible_v<T, const char *>)
            std::fputs(v, file);
        else
            std::fprintf(file, "%lld", static_cast<long long>(v));
    };
    unsigned i = 0;
    ((i++ ? std::fputc(',', file) : 0, field(values)), ...);
    std::fputc('\n', file);
}
inline const char *label(Head mode) {
    return mode == Head::Forward ? "forward" : mode == Head::Reverse ? "reverse" : "double";
}

inline int difference(Stereo x, Stereo y) { return std::max(std::abs(x.l - y.l), std::abs(x.r - y.r)); }

struct Compare {
    Word wrongMain = 0, wrongOther = 0, wrongRecord = 0, wrongOut = 0, finalBad = 0;
    Word crossings = 0, mainWraps = 0, otherWraps = 0, clipped = 0, peakError = 0;
    Word firstDifferent = Never, seamError = 0, jump = 0, outCrc = ~0u;
    Stereo previous{}, previousRef{};
};

// Test oracle only. A complete unpaged, host-only tape sits outside the
// modeled memory budget. Index each individual stereo frame, holding writes
// until after all readers finish. No queue, file tags or page lookup here.
struct Reference {
    std::vector<Stereo> samples;
    Compare stats{};
    explicit Reference(Word length) : samples(length * Frames) {}
    void check(const char *id, Word tick, Head mode, const Inputs &in, const Audio &live,
               const Audio &replacement, const Audio &out, FILE *seams, FILE *probes) {
        const Word count = samples.size(), base = tick * Frames % count;
        Word address = 0;
        Audio next;
        auto &c = stats;
        Word move = 0;
        for (Word i = 0; i < Frames; i++) {
            const Word p = base + i;
            Stereo moving{};
            if (mode == Head::Reverse)
                address = (count + count / 2 + Frames - 1 - p) % count;
            if (mode == Head::Double)
                address = (count / 2 + 2 * p) % count;
            if (mode != Head::Forward) {
                moving = samples[address];
                if ((i == 0 || (mode == Head::Double && i == Frames / 2)) &&
                    address / Frames == base / Frames)
                    ++c.crossings;
            }
            const auto old = samples[p], dry = live.samples[i];
            while (move + 1 < 11 && curve.moves[move + 1].frame <= p)
                ++move;
            const int gain = curve.moves[move].feedback;
            auto limit = [](int v) { return int16_t(std::clamp(v, -32768, 32767)); };
            const int l = dry.l + int(int64_t(old.l) * gain / 10000);
            const int r = dry.r + int(int64_t(old.r) * gain / 10000);
            next.samples[i] = {limit(l), limit(r)};
            c.clipped += l != limit(l) || r != limit(r);
            Stereo ref{limit((old.l + dry.l) / 2 + moving.l / 4), limit((old.r + dry.r) / 2 + moving.r / 4)};
            auto got = out.samples[i];
            const bool wrong0 = !(in.data[0].samples[i] == old);
            const bool wrong1 = !(in.other(mode, i) == moving);
            const bool wrong2 = !(replacement.samples[i] == next.samples[i]);
            c.wrongMain += wrong0;
            c.wrongOther += wrong1;
            c.wrongRecord += wrong2;
            c.wrongOut += !(got == ref);
            if (wrong0 || wrong1 || wrong2 || !(got == ref))
                c.firstDifferent = std::min(c.firstDifferent, tick * Frames + i);
            c.peakError = std::max(c.peakError, Word(difference(got, ref)));
            const bool wraps = tick && p == 0;
            const bool other = tick && ((mode == Head::Reverse && address == count - 1) ||
                                        (mode == Head::Double && address == 0));
            if (wraps || other) {
                c.mainWraps += wraps;
                c.otherWraps += other;
                const int jumpL = got.l - c.previous.l, jumpR = got.r - c.previous.r;
                const int expectL = ref.l - c.previousRef.l, expectR = ref.r - c.previousRef.r;
                const int err = std::max(std::abs(jumpL - expectL), std::abs(jumpR - expectR));
                c.jump = std::max(c.jump, Word(difference(got, c.previous)));
                c.seamError = std::max(c.seamError, Word(err));
                row(seams, id, tick * Frames + i, wraps, other, jumpL, jumpR, expectL, expectR, err);
            }
            if (p == 0 || p == 489 || (p >= 308416 && p <= 308418) || p == count - 1)
                row(probes, id, tick * Frames + i, p, gain, dry.l, dry.r, in.data[0].samples[i].l,
                    in.data[0].samples[i].r, in.other(mode, i).l, in.other(mode, i).r,
                    replacement.samples[i].l, replacement.samples[i].r, got.l, got.r);
            c.previous = got;
            c.previousRef = ref;
        }
        std::copy_n(next.samples, Frames, samples.begin() + base);
        c.outCrc = update(c.outCrc, &out, sizeof out);
    }
    void verify(Word index, const Audio &page, bool valid) {
        const auto *old = samples.data() + index * Frames;
        stats.finalBad += !valid || std::memcmp(&page, old, sizeof page) != 0;
    }
};

// Capacity-only model with direct resident PCM access. Uses a snapshot at
// page start to preserve the same read-before-overdub contract as storage.
struct Resident {
    std::vector<Audio> ring;
    Head head;
    Word tick = 0;
    Resident(Word length, Word capacity, Head mode) : head(mode) {
        require(length && length <= capacity / sizeof(Audio), "tape does not fit memory bank");
        ring.resize(length);
    }
    void window(Inputs &in, const Audio &previous) {
        const Word size = ring.size();
        if (tick)
            ring[(tick - 1) % size] = previous;
        for (unsigned i = 0; i < lanes(head); ++i)
            in.data[i] = ring[wanted(head, size, tick, i) % size];
        ++tick;
    }
    void drain(const Audio &last) { ring[(tick - 1) % ring.size()] = last; }
};

template <class Backend>
void render(const char *id, Word length, Word ticks, Head head, bool echo, Backend &service,
            Reference &oracle, FILE *seams, FILE *probes, FILE *events) {
    Effect effect{head, curve};
    Source synth;
    Inputs in{};
    Audio live{}, output{}, replacement{};
    for (Word tick = 0; tick < ticks; ++tick) {
        if (tick % 128 == 0)
            checkpoint();
        service.window(in, replacement);
        synth.render(live, tick, length, echo);
        for (unsigned i = 0; i < Frames; i += mm::Frames)
            effect.slot(in, live.samples + i, output.samples + i, replacement.samples + i, i,
                        (tick % length) * Frames + i);
        Word before = oracle.stats.wrongOut;
        oracle.check(id, tick, head, in, live, replacement, output, seams, probes);
        if constexpr (std::is_same_v<Backend, Service<true>>) {
            auto &s = service.last;
            Word wrong = oracle.stats.wrongOut - before;
            const Word p = tick % length;
            if (s.dropped || s.missed || s.stale || s.bad || wrong ||
                (tick >= length - 16 && tick < length + 60))
                row(events, id, tick, p, s.ahead, s.queued, s.missed, s.bad, s.stale, s.dropped, wrong);
        }
    }
    service.drain(replacement);
}
} // namespace tape
