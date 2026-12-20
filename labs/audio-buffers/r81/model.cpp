#include "grouped.hpp"
#include <cassert>
#include <cstdio>

using namespace d0;
int main() {
    unsigned checks = 0;
    for (unsigned id = 200; id < 230; ++id) {
        unsigned plan = grouped::offer(id);
        if (!plan)
            continue;
        for (unsigned mask = 0; mask < 64; ++mask) {
            Lease l{};
            assert(l.open(id, plan) && !l.open(id, plan));
            l.mask = mask & 7;
            l.proposed = mask & 8;
            l.committed = mask & 16;
            l.spent = mask & 32;
            for (unsigned b = A; b <= C; ++b) {
                Setup s{id, b, false, false, Play};
                Queue q{};
                grouped::make(q, s, l);
                unsigned size = b == A ? 16 : 15;
                assert(q.used == s.count() * size);
                if (mask == 31)
                    std::printf("GP%04u %c ", id, 'A' + b);
                for (unsigned f = 0; f < s.count(); f++) {
                    const auto *p = q.tx + f * size;
                    if (b != A) {
                        assert(p[0] == s.number(f) && p[1] == 207);
                        p += 2;
                    }
                    for (unsigned i = 0; i < 256; i++) {
                        unsigned j = b == A ? i : i - 44;
                        unsigned symbol =
                            j < (b == A ? 256u : 208u) ? (p[j / 16] >> (30 - 2 * (j % 16))) & 3u : 0;
                        ++checks;
                        if (i < 32)
                            assert(symbol == (b == A ? 1 + 2 * ((s.number(f) >> (31 - i)) & 1u) : 0));
                        if (i >= 252 || (i >= 32 && mask != 31))
                            assert(symbol == 0);
                        if (mask == 31)
                            std::putchar("-0?1"[symbol]);
                    }
                }
                if (mask == 31)
                    std::putchar('\n');
            }
        }
    }
    std::fprintf(stderr, "%u queue positions checked\n", checks);
}
