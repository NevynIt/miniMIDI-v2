#pragma once
#include <cstdint>
#include <type_traits>

// R67 finite permission with R72's shifted follower window. The common
// bootstrap reserves the A number and one fixed ballot slot per voter.
// No host command can supply a vote, a map to a follower or a commit.
namespace d0 {
enum Board : unsigned { A, B, C, Idle };
enum Phase : unsigned { Proposal, Votes, Decision, Play, Isolated };
enum Test : unsigned { Plain, Wide, Vanish, NoVote, Late, Damaged, Starved, Cut };
constexpr unsigned Frames = 12, RX = 32 * Frames, Samples = 32000;
constexpr uint32_t WidePlan = 0x39420103, Rotate = 0x39c6020c;
constexpr unsigned order[][3] = {{A, B, C}, {B, A, C}, {C, A, B}, {C, B, A}, {B, C, A}, {A, C, B}};
struct Setup {
    unsigned id = 0, board = Idle;
    bool separate = false, pad = false;
    Phase phase = Isolated;
    Test test = Plain;
    unsigned writer = Idle, level = 0;
    unsigned lane() const { return separate ? board : 0; }
    unsigned count() const {
        if (phase == Isolated)
            return 3;
        if (phase == Votes)
            return 3;
        if (phase == Play)
            return test == Wide ? 3 : Frames;
        return 1;
    }
    unsigned start() const { return phase == Proposal ? 0 : phase == Votes ? 1 : phase == Decision ? 4 : 5; }
    unsigned cut() const { return phase == Play && test == Cut; }
    unsigned bits() const { return cut() ? 128 : count() * 256; }
    uint32_t number(unsigned i) const { return 0xd3000000u | (id << 8) | (start() + i); }
    unsigned size() const { return count() * 2500 + 1800; }
};
inline uint32_t stamp(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}
inline uint32_t voice(unsigned id, unsigned i, unsigned b) {
    return 0x80000000u | ((b + 1u) << 28) | ((i & 15u) << 24) |
           (stamp((id << 12) | (i << 4) | b) & 0x00ffffff);
}
struct Lease {
    unsigned id = 0, plan = 0, mask = 0;
    bool proposed = false, committed = false, spent = false;
    uint32_t approval(unsigned who) const { return stamp(plan ^ (id << 12) ^ (0xace10000u + who)); }
    uint32_t commit() const { return stamp(plan ^ (id << 12) ^ 0x39434d54u); }
    bool open(unsigned n, uint32_t map) {
        if (!n || n <= id || n > 65535)
            return false;
        *this = {n, map};
        return true;
    }
    bool permits(const Setup &s) const { return s.id == id && proposed && mask == 7 && committed && !spent; }
    unsigned owner(const Setup &s, unsigned i, unsigned w) const {
        if (w >= 8)
            return Idle;
        if (s.phase == Isolated)
            return w == 2 + i * 2 ? s.writer : Idle;
        if (w == 0)
            return A;
        if (s.phase == Proposal)
            return w == 4 ? A : Idle;
        if (!proposed || id != s.id)
            return Idle;
        if (s.phase == Votes)
            return w == 4 && !(s.test == NoVote && i == B) ? i : Idle;
        if (s.phase == Decision)
            return mask == 7 && w == 4 ? A : Idle;
        if (!permits(s) || (s.test == Damaged && i >= 2))
            return Idle;
        if (plan == WidePlan)
            return w == 4 && i < 3 ? i : Idle;
        if (plan != Rotate || w % 2)
            return Idle;
        unsigned b = order[i % 6][w / 2 - 1];
        return b == B && s.test == Vanish ? Idle : b;
    }
    uint32_t value(const Setup &s, unsigned i, unsigned w, unsigned who) const {
        if (s.phase == Isolated)
            return i == 2 ? (s.level ? ~0u : 0u) : voice(0, i, who);
        if (!w)
            return s.number(i) ^ (s.phase == Play && s.test == Damaged && i == 2 ? 0x04000000u : 0);
        if (s.phase == Proposal)
            return plan;
        if (s.phase == Votes)
            return approval(who);
        if (s.phase == Decision)
            return commit();
        return voice(id, i, who);
    }
};
struct Queue {
    uint32_t tx[16 * Frames];
    unsigned used;
    template <unsigned first = 40, class Fill = decltype(nullptr)>
    void make(const Setup &s, const Lease &grant, Fill fill = nullptr) {
        used = 0;
        for (unsigned i = 0; i < s.count(); ++i) {
            uint32_t pairs[16]{};
            if constexpr (std::is_same_v<Fill, decltype(nullptr)>) {
                for (unsigned w = 0; w < 8; w++) {
                    unsigned who = grant.owner(s, i, w);
                    if (who != s.board)
                        continue;
                    uint32_t v = grant.value(s, i, w, who);
                    for (unsigned j = 0; j < 32; j++)
                        pairs[2 * w + j / 16] |= (1u | (((v >> (31 - j)) & 1u) << 1)) << (30 - 2 * (j % 16));
                }
            } else {
                fill(i, pairs);
            }
            if (s.board == A) {
                for (auto x : pairs)
                    tx[used++] = x;
            } else {
                // Isolated followers see only the one-bit FS pulse on
                // the test comparator. In all group modes they read GP4.
                tx[used++] = s.phase == Isolated ? 0x80000000u : s.number(i);
                static_assert(first == 40 || first == 44 || first == 48);
                constexpr unsigned shift = 2 * (first - 32);
                if constexpr (first == 48) {
                    // The follower consumes a filler after its comparison word.
                    // This keeps DMA at a power of two words per frame.
                    tx[used++] = 0;
                    tx[used++] = 207;
                    for (unsigned j = 3; j < 16; ++j)
                        tx[used++] = pairs[j];
                } else {
                    tx[used++] = 207;
                    for (unsigned j = 2; j < 15; j++)
                        tx[used++] = (pairs[j] << shift) | (pairs[j + 1] >> (32 - shift));
                }
            }
        }
        if (s.phase == Play && s.test == Starved && s.board == B)
            used = 8;
    }
};
inline uint32_t word(const uint32_t *raw, unsigned lane, unsigned frame, unsigned w) {
    uint32_t v = 0;
    for (unsigned j = 0; j < 32; j++)
        v = v * 2 + ((raw[frame * 32 + w * 4 + j / 8] >> (28 - 4 * (j % 8) + lane)) & 1u);
    return v;
}
inline uint32_t checksum(const uint8_t *src, unsigned n) {
    uint32_t h = 2166136261u;
    while (n--)
        h = (h ^ *src++) * 16777619u;
    return h;
}
} // namespace d0
