#pragma once
#include "../r39/plan.hpp"
#include "allocate.hpp"

// One R39 grant, one contiguous turn per writer. All offsets are wire bits.
// One frame contains the number, whole samples, optional test bits and three
// equal gaps. Each numbered follower consumes 13 words of 16 data/OE pairs.
namespace grouped {
using namespace d0;
#ifdef STREAM_PCM
constexpr unsigned First = 48;
#else
constexpr unsigned First = 44;
#endif
struct Layout {
    unsigned gap, a, peer, tail;
#ifdef DENSE_PCM
    unsigned sync = 32;
    constexpr unsigned width() const {
        return sync;
    }
#else
    constexpr unsigned width() const {
        return 32;
    }
#endif
    constexpr unsigned end() const {
        return width() + 16 * (a + 2 * peer) + tail + 3 * gap;
    }
};
constexpr Layout maps[] = {
    {32, 4, 2, 0},    {16, 3, 4, 0},    {8, 4, 4, 8},     {4, 5, 4, 4},
#ifdef STREAM_PCM
    {2, 5, 4, 10},    {1, 5, 4, 13},    {0, 6, 4, 0},
#ifdef DENSE_PCM
    {4, 6, 4, 4, 16}, {4, 2, 6, 4, 16}, {0, 5, 5, 0, 16},
#endif
#endif
};
constexpr uint32_t tag(Layout m) {
    return (m.width() == 16 ? 0x82000000u : 0x81000000u) | (m.gap << 16) | (m.a << 12) | (m.peer << 8) |
           m.tail;
}
constexpr bool fits() {
    for (auto m : maps) {
        if (m.end() != 256 || m.width() + 16 * m.a + m.gap < First || 256 - m.gap > First + 208)
            return false;
        if (m.width() == 16) {
            uint8_t counts[] = {uint8_t(m.a), uint8_t(m.peer), uint8_t(m.peer)};
            pcm16::Frame frame{};
            if (!pcm16::allocate(frame, counts, 3, m.gap, First) || frame.spareBits != m.tail ||
                frame.start[0] != 16 || frame.start[1] != 16 + 16 * m.a + m.gap ||
                frame.start[2] != frame.start[1] + 16 * m.peer + m.gap)
                return false;
        }
    }
    return true;
}
static_assert(fits());
constexpr uint32_t offer(unsigned id) {
    return id % 10 < sizeof(maps) / sizeof(maps[0]) ? tag(maps[id % 10]) : 0;
}
inline const Layout *lookup(uint32_t value) {
    for (auto &m : maps)
        if (value == tag(m))
            return &m;
    return nullptr;
}
inline bool valid(uint32_t plan) {
    return lookup(plan) != nullptr;
}
inline unsigned pcm(unsigned id, unsigned f, unsigned b, unsigned ch) {
    switch (f / 2) {
    case 0:
        return 0;
    case 1:
        return 65535;
    case 2:
        return b == A ? 0x5555 : b == B ? 0xaaaa : 0x5555;
    case 3:
        return b == A ? 0xaaaa : b == B ? 0x5555 : 0xaaaa;
    default:
        return stamp((id << 12) | (f << 8) | (b << 4) | ch) & 65535;
    }
}
// The extra bits stay with the last writer. Drive them deliberately
// so the gap into A's next number has exactly the advertised length.
template <class Emit> inline void payload(const Setup &s, const Lease &l, unsigned f, Emit emit) {
    auto m = lookup(l.plan);
    if (!m || !l.permits(s) || (s.test == Damaged && f >= 2))
        return;
    unsigned pos = m->width();
    unsigned second = ((f ^ (s.id / 10)) & 1u) ? C : B;
#ifdef DENSE_PCM
    if (m->width() == 16)
        second = (s.id / 10) & 1 ? C : B; // one fixed order per committed map
#endif
    for (unsigned k = 0; k < 3; k++) {
        unsigned who = k == 0 ? A : k == 1 ? second : B + C - second;
        bool vacant = s.test == Vanish && who == B;
        for (unsigned j = 0; j < (k ? m->peer : m->a); ++j) {
            if (!vacant)
                emit(who, pos, 16, pcm(s.id, f, who, j));
            pos += 16;
        }
        if (k == 2 && m->tail) {
            if (!vacant)
                emit(who, pos, m->tail, (f / 2) & 1u ? (1u << m->tail) - 1 : 0u);
            pos += m->tail;
        }
        pos += m->gap;
    }
}
inline void make(Queue &q, const Setup &s, const Lease &l) {
    if (s.phase != Play)
        return q.make<First>(s, l);
    q.make<First>(s, l, [&](unsigned f, uint32_t(&pairs)[16]) {
        auto emit = [&](unsigned b, unsigned pos, unsigned n, uint32_t v) {
            if (b != s.board)
                return;
            for (unsigned j = 0; j < n; ++j) {
                unsigned bit = pos + j, pair = 1 | (((v >> (n - 1 - j)) & 1u) << 1);
                pairs[bit / 16] |= pair << (30 - 2 * (bit % 16));
            }
        };
        emit(A, 0, 32, s.number(f) ^ ((s.test == Damaged && f == 2) ? 0x04000000u : 0u));
        payload(s, l, f, emit);
    });
}
inline unsigned check(const Setup &s, const Lease &l, const uint32_t *raw) {
    unsigned bad = 0;
    for (unsigned f = 0; f < s.count(); ++f)
        payload(s, l, f, [&](unsigned b, unsigned pos, unsigned n, unsigned want) {
            unsigned lane = s.separate ? b : 0, v = 0;
            for (unsigned i = pos; i < pos + n; ++i)
                v = (v << 1) | ((raw[32 * f + i / 8] >> (28 - 4 * (i % 8) + lane)) & 1u);
            if (v != want)
                bad |= 1u << b;
        });
    return bad;
}
} // namespace grouped
