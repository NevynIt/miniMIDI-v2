#pragma once
#include "schedule.hpp"

// R67 bounded flight. Dedicated wires bootstrap one finite grant. Never
// renew on silence, never extend the old map, never reuse a spent decision.
namespace trial {
using namespace test38;
constexpr unsigned First = 32766, Switch = 32768, End = 32778, Len = End - First;
constexpr unsigned Train = 112, Start = First - Train, Vote = 32, Decide = 48, Final = 80;
constexpr unsigned Short = 2 * 15 + 5, Samples = 32000;
constexpr uint16_t source[][16] = {
#include "window.inc"
};
static_assert(std::size(source) == Len && Switch == maps[0].end * Frames);
enum Take {
    Base,
    Missed,
    Normal,
    Periodic,
    Interval,
    PerFrame,
    Join,
    NoA,
    NoB,
    NoC,
    DelayAck,
    Old,
    Wrong,
    Lost,
    LoseA,
    LoseB,
    LoseC,
    Post,
    Missing,
    Repeat,
    Invalid,
    Starve,
    LateDMA,
    Low,
    High,
    Resume,
    Halt,
    HaltBad,
    Reset,
    Pad,
    Recover,
    Count
};
constexpr const char *labels[]{"base",   "missed", "normal", "periodic", "interval", "perframe", "join",
                               "noA",    "noB",    "noC",    "delay",    "old",      "wrong",    "lost",
                               "loseA",  "loseB",  "loseC",  "post",     "missing",  "repeat",   "invalid",
                               "starve", "late",   "low",    "high",     "resume",   "halt",     "haltbad",
                               "reset",  "pad",    "recover"};
static_assert(std::size(labels) == Count);
inline bool broken(Take t) { return t == Missing || t == Repeat || t == Invalid || t == HaltBad; }
inline uint32_t ticket(unsigned session, unsigned n, bool periodic = false) {
    // Epoch implicit in the session's immutable plan. Coarse test holds
    // the same number over four frames, including a change of map.
    if (periodic)
        n -= (n - First) % 4;
    return 0x67000000u | (session << 16) | n;
}
struct Packet {
    uint32_t sync, kind, id, epoch, start, end, owners, check;
    void seal() {
        check = 0x6710;
        for (auto w : {sync, kind, id, epoch, start, end, owners})
            check = lane37::mix(check, w);
    }
    bool valid(unsigned session, unsigned n, unsigned k, unsigned who) const {
        Packet p = *this;
        p.seal();
        return sync == ticket(session, n) && kind == k && id == who && epoch == 2 && start == Switch &&
               end == End && owners == maps[1].owners && check == p.check;
    }
};
static_assert(sizeof(Packet) == 32);
enum { Beacon = 0x6701, Ack = 0x6702, Commit = 0x6703 };
inline Packet packet(unsigned sess, unsigned i, unsigned kind, unsigned who) {
    Packet p{ticket(sess, Start + i), kind, who, 2, Switch, End, maps[1].owners, 0};
    p.seal();
    return p;
}
// Every vote is conditional on the old lease already ending at Switch.
// A sends a commit only if its own RX wire and BOTH peer wires agree.
struct Grant {
    unsigned session = 0, first = 0, second = 0, mask = 0, sent = 0, committed = 0, lost = 0, last = 0;
    bool permits(unsigned n) const {
        return first && second == first + 1 && !lost && n >= First && n < End &&
               (n < Switch || (committed && mask == 7));
    }
    void vote(const Packet &p, unsigned b) {
        if (p.valid(session, Start + Vote, Ack, b))
            mask |= 1u << b;
    }
    bool approve() const { return !lost && mask == 7 && sent && last == Start + Decide; }
    void accept(const Packet &p) {
        committed = !lost && mask == 7 && sent && last == Start + Final && p.valid(session, last, Commit, A);
    }
};
inline uint32_t payload(unsigned i, unsigned w) {
    // Keep bit 133 in exactly its R37 position. Each 32-bit MCU word
    // has one owner. A/B alternate between words 2 and 4, C has word 6.
    const auto &v = source[i];
    bool after = First + i >= Switch;
    switch (w) {
    case 2:
        return (uint32_t(v[after ? 2 : 1]) << 16) | v[10];
    case 4:
        return (uint32_t(v[8]) << 16) | v[after ? 1 : 2];
    case 6:
        return (uint32_t(v[3]) << 16) | v[after ? 13 : 9];
    default:
        return 0;
    }
}
inline unsigned owner(unsigned n, unsigned word) {
    return maps[n >= Switch].owner(word == 2 ? 10 : word == 4 ? 8 : 3);
}
// A generates the clock and its own guard sequence. B/C read A's first
// 32 bits and compare against a finite DMA program before driving.
struct Flight {
    uint32_t pulses[16 * Len];
    void prepare(unsigned b, Take t, const Grant &g) {
        for (unsigned i = 0; i < Len; ++i) {
            unsigned n = i + First;
            uint32_t token = ticket(g.session, n, t == Periodic);
            if (t == Interval && (i + 1) % 4)
                token = 0; // Every fourth frame since the last training beacon.
            bool fail = broken(t) && n >= Switch;
            uint32_t p[16]{};
            if (b == A) {
                if (fail && n == Switch) {
                    if (t == Repeat)
                        --token;
                    else if (t == Invalid)
                        token ^= 1u << 20;
                    else
                        token = 0;
                }
                p[0] = encode(token >> 16, token);
                p[1] = encode(token, token);
            }
            for (unsigned w : {2u, 4u, 6u}) {
                bool on = g.permits(n) && b == owner(n, w) && !(b == A && fail);
                auto v = payload(i, w);
                p[2 * w] = encode(v >> 16, on);
                p[2 * w + 1] = encode(v, on);
            }
            if (b == A)
                std::copy_n(p, 16, pulses + 16 * i);
            else {
                // Pairs for bits 40..247. Time for the comparison and
                // the following prefetch comes out of the blank words.
                auto *d = pulses + 15 * i;
                *d++ = token;
                *d++ = 207;
                for (unsigned j = 2; j < 15; ++j)
                    *d++ = (p[j] << 16) | (p[j + 1] >> 16);
            }
        }
    }
};
} // namespace trial
