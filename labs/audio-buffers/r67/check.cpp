#include "permit.hpp"
#include <cassert>
#include <cstdio>
using namespace trial;
int main() {
    unsigned tested = 0, rejected = 0, edges = 0;
    for (unsigned ack = 0; ack < 8; ++ack)
        for (unsigned final = 0; final < 8; ++final)
            for (unsigned loss = 0; loss < 8; ++loss) {
                Grant gs[3]{};
                for (unsigned b = 0; b < 3; ++b) {
                    auto &g = gs[b];
                    g = {5, Start, Start + 1, 0, 1, 0, 0, Start + Decide};
                    for (unsigned who = 0; who < 3; ++who)
                        if (ack >> who & 1)
                            g.vote(packet(5, Vote, Ack, who), who);
                    assert(g.approve() == (ack == 7));
                    g.last = Start + Final;
                    g.lost = loss >> b & 1;
                    if (final >> b & 1)
                        g.accept(packet(5, Final, Commit, A));
                }
                for (unsigned n = First; n < End + 1; ++n)
                    for (unsigned ch = 0; ch < 16; ++ch) {
                        unsigned active = 0;
                        for (unsigned b = 0; b < 3; ++b)
                            if (gs[b].permits(n) && maps[n >= Switch].owner(ch) == b)
                                ++active;
                        assert(active <= 1 && (n < Switch || ack == 7 || !active) && (n < End || !active));
                        ++tested;
                    }
            }
    // Complete R37 transitions, all subsets of positive votes, received
    // finals and parked boards, with a delayed or missing final.
    for (unsigned m = 1; m < std::size(maps); ++m)
        for (unsigned ch = 0; ch < 16; ++ch) {
            auto &old = maps[m - 1], &next = maps[m];
            if (old.owner(ch) == next.owner(ch))
                continue;
            ++edges;
            for (unsigned bits = 0; bits < 512; ++bits)
                for (unsigned k = next.start - 1; k <= next.start + 1; ++k) {
                    unsigned writers = 0;
                    for (unsigned b = 0; b < 3; ++b) {
                        if (bits & (64u << b))
                            continue;
                        writers += k < old.end && b == old.owner(ch);
                        writers +=
                            k >= next.start && (bits & 7) == 7 && (bits & (8u << b)) && b == next.owner(ch);
                    }
                    assert(writers <= 1);
                    ++tested;
                }
        }
    for (unsigned b = 0; b < 3; ++b)
        for (unsigned i = 0; i < 8; ++i) {
            Grant g{3};
            auto p = packet(3, Vote, Ack, b);
            uint32_t *fields[] = {&p.sync, &p.kind, &p.id, &p.epoch, &p.start, &p.end, &p.owners, &p.check};
            *fields[i] ^= 1;
            if (i < 7)
                p.seal();
            g.vote(p, b);
            assert(!g.mask);
            ++rejected;
        }
    // Emulate the exact bit-pair program, including a one-frame slip.
    for (Take t : {Normal, PerFrame, Interval, Periodic, Missing, Repeat, Invalid}) {
        Flight f[3]{};
        for (unsigned b = 0; b < 3; ++b)
            f[b].prepare(b, t, Grant{7, Start, Start + 1, 7, 1, 1});
        bool live[3] = {true, true, true};
        unsigned multi = 0;
        for (int i = 0; i < int(Len); ++i) {
            uint32_t got = 0;
            for (int j = 0; j < 32; ++j)
                got = (got << 1) | ((f[A].pulses[16 * i + j / 16] >> (31 - 2 * (j % 16))) & 1);
            for (int j = 40; j <= 247; ++j) {
                unsigned drive = 0;
                for (unsigned b = 0; b < 3; ++b) {
                    int r = i - (((t == Periodic || t == Interval) || t == PerFrame) && b == B);
                    if (r < 0)
                        continue;
                    auto *p = f[b].pulses + (b ? 15 : 16) * r;
                    if (b && p[0] != got)
                        live[b] = false;
                    int x = b ? j - 40 : j;
                    unsigned on = live[b] && (p[(b ? 2 : 0) + x / 16] >> (30 - 2 * (x % 16)) & 1);
                    drive |= on << b;
                }
                multi += (drive & (drive - 1)) != 0;
                if (i == 2 && j == 133)
                    assert(drive == ((t == Periodic || t == Interval) ? 3u : broken(t) ? 0u : 1u));
            }
        }
        assert(multi == ((t == Periodic || t == Interval) ? 32u : 0u));
        printf("%s multi=%u\n", labels[t], multi);
    }
    printf("%u changed positions, %u cases, %u rejected vote mutations\n", edges, tested, rejected);
}
