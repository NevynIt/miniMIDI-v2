#pragma once
#include "adapter.hpp"
#include "control.hpp"

// Silent R109 fixture. The same producer and verifier run off-rig and in
// each panel ELF. Numbers here never feed the local speaker or USB audio.
namespace r120::fixture {
constexpr unsigned Delay = 8; // Eight blocks on C in addition to the worker hop
constexpr unsigned index(Role r) { return unsigned(r); }

inline uint32_t marker(Role sender, uint32_t k, unsigned i) {
    // Includes first-bit changes across FS, distinct senders and sample number.
    uint32_t x = (Frames * k + i) * 0x9e3779b9u ^ ((1u + index(sender)) * 0x5ca7a1d3u);
    return x ^ (x >> 15);
}
inline uint8_t offset(uint32_t k) { return uint8_t((k + 47) % Frames); }
inline uint8_t velocity(uint32_t k) { return uint8_t(32 + (k % 96)); }
inline Event note(uint32_t k, Role from) {
    return {offset(k),
            uint8_t(from),
            100 + index(from),
            3,
            uint8_t(k & 1 ? 0x80 : 0x90),
            62,
            uint8_t(k & 1 ? 0 : velocity(k))};
}
inline void impulse(Stereo &s, uint32_t k, int l, int r) {
    const unsigned i = 2 * offset(k);
    s.pcm[i] = int16_t(l);
    s.pcm[i + 1] = int16_t(r);
}
inline void testPair(Stereo &s, Role sender, uint32_t k) {
    if (sender == Role::A)
        impulse(s, k, 1000 + int(k & 255), -2701);
    else
        impulse(s, k, -12003, 7000 + int(k & 255));
}

struct Voice {
    void reset() {}
    bool process48(const Work &x, Stereo &s) {
        // A sparse voice keyed by the actual incoming note offset and velocity.
        for (unsigned j = 0; j < x.notes.count; ++j) {
            const Event &e = x.notes.events[j];
            if ((e.status & 0xf0) == 0x90 && e.b) {
                s.pcm[e.offset * 2] = int16_t(128 * e.b);
                s.pcm[e.offset * 2 + 1] = int16_t(-64 * e.b);
            }
        }
        return true;
    }
};
struct Room {
    Stereo history[Delay]{};
    unsigned at = 0, filled = 0;
    void reset() { at = filled = 0; } // unread history remains inaccessible until rewritten
    bool process48(const Work &x, Stereo &s) {
        if (filled == Delay) {
            for (unsigned i = 0; i < Frames * 2; ++i)
                s.pcm[i] = int16_t(history[at].pcm[i ^ 1] / 2);
        } else
            ++filled;
        history[at] = x.send;
        at = (at + 1) % Delay;
        return true;
    }
};

inline void prepare(Peer p, uint32_t k, Wire &tx) {
    tx.begin(p, k);
    Stereo s{};
    Batch events{};
    events.append(note(k, p.role));
    if (p.role == Role::A) {
        impulse(s, k, 32767, -32768);
        tx.put(Main, s);
        impulse(s, k, 8192, -12288);
        tx.put(Send, s);
        impulse(s, k, 2048, 0);
        tx.put(Aux, s);
        tx.midi(Notes, events);
    }
    if (p.role != Role::B) {
        testPair(s, p.role, k);
        tx.put(Bridge, s);
        tx.midi(Computer, events);
    }
    for (unsigned i = 0; i < Frames; ++i) {
        const auto m = marker(p.role, k, i);
        tx.set(i, 13, uint16_t(m >> 16));
        tx.set(i, 14, uint16_t(m));
    }
    tx.mark(3u << 13);
}

// Independent expected signals. Compare sparse impulses and dense tags on
// every frame. This catches swapped data pairs even under a fresh checksum.
inline bool verify(const Input &in, Role r, uint32_t k) {
    if (!in.ok())
        return false;
    const auto &w = *in.raw();
    const unsigned i0 = offset(k);
    const bool warm = k >= Hop;
    const unsigned j = warm ? offset(k - Hop) : Frames;
    const unsigned echo = k >= Hop + Delay ? offset(k - Hop - Delay) : Frames;
    const uint32_t voice = warm && !((k - Hop) & 1) ? velocity(k - Hop) : 0;
    const uint32_t computer = r == Role::A ? (uint32_t(1000 + (k & 255)) << 16 | uint16_t(-2701))
                              : r == Role::C
                                  ? (uint32_t(uint16_t(-12003)) << 16 | (7000 + (k & 255)))
                                  : 0;
    if (in.has(Main) != (r == Role::A || warm) ||
        in.has(Send) != (r == Role::A || (r == Role::C && warm)) || in.has(Aux) != (r == Role::A) ||
        in.has(Bridge) != (r != Role::B) || in.has(Notes) != (r == Role::A) ||
        in.has(Computer) != (r != Role::B) || !in.has(13) || !in.has(14))
        return false;
    for (unsigned i = 0; i < Frames; ++i) {
        const uint32_t *p = &w.data[i * Words];
        const uint32_t main = r == Role::A ? (i == i0 ? 0x7fff8000u : 0)
                              : r == Role::B
                                  ? (i == j ? (voice << 23 | uint16_t(0u - 64 * voice)) : 0)
                                  : (i == echo ? 0xe8001000u : 0);
        const uint32_t send =
            ((r == Role::A && i == i0) || (r == Role::C && i == j)) ? 0x2000d000u : 0;
        if (p[1] != main || p[2] != send || p[3] != (i == i0 ? computer : 0) ||
            p[4] != ((r == Role::A && i == i0) ? 0x08000000u : 0) ||
            (uint32_t(w.get(i, 13)) << 16 | w.get(i, 14)) != marker(r, k, i))
            return false;
    }
    for (Port port : {Notes, Computer}) {
        if (!in.has(port))
            continue;
        Batch got{};
        if (!in.read(port, got) || got.count != 1 || got.loss)
            return false;
        const auto &e = got.events[0];
        if (e.offset != i0 || e.session != 100 + index(r) || e.source != index(r) ||
            e.length != 3 || e.a != 62 || e.status != (k & 1 ? 0x80 : 0x90) ||
            e.b != (k & 1 ? 0 : velocity(k)))
            return false;
    }
    return true;
}

struct LaneStats {
    uint32_t good = 0, bad = 0, firstBad = UINT32_MAX, digest = 0;
    uint32_t expected = 0, actual = 0;
    Result why = Result::Ok;
    void score(const Input &in, const Wire &wire, Role r, uint32_t k) {
        if (verify(in, r, k))
            ++good;
        else {
            if (!bad) {
                firstBad = k;
                why = in.result;
                expected = k;
                actual = wire.number();
            }
            ++bad;
        }
        digest = (digest << 5 | digest >> 27) ^ wire.read32(46);
    }
};

template <Role Local> struct Station {
    Plan plan{};
    LaneStats report[3]{};
    Voice voice{};
    Room room{};
    uint32_t sent = 0, rejects = 0;
    void begin(uint32_t run) {
        // Bench participants use an explicitly agreed fresh take ID. A real
        // graph supplies plan.boot[] from its verified inventory instead.
        plan = {run, 1, 1, {1, 2, 3}};
        for (auto &r : report)
            r = {};
        voice.reset();
        room.reset();
        sent = rejects = 0;
    }
    void prime(uint32_t k, Wire &tx) {
        prepare(plan.peer(Local), k, tx);
        tx.seal();
    }
    void step(uint32_t k, const Wire *a, const Wire *b, const Wire *c, Wire *tx) {
        Input ia(a, plan.peer(Role::A), k);
        report[0].score(ia, *a, Role::A, k);
        if constexpr (Local != Role::D) {
            Input ib(b, plan.peer(Role::B), k), ic(c, plan.peer(Role::C), k);
            report[1].score(ib, *b, Role::B, k);
            report[2].score(ic, *c, Role::C, k);
            prepare(plan.peer(Local), k + Hop, *tx);
            if constexpr (Local == Role::B) {
                if (!process48(voice, work(ia, k), *tx))
                    ++rejects;
            }
            if constexpr (Local == Role::C) {
                auto x = work(ia, k);
                if (!process48(room, x, *tx))
                    ++rejects;
                if (x.input)
                    tx->put(Send, x.send);
            }
            tx->seal();
            ++sent;
        }
    }
};
} // namespace r120::fixture
