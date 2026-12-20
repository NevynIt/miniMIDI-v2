#include "plan.hpp"
#include <cassert>
#include <cstdio>
using namespace d0;
int main() {
    unsigned count = 0;
    for (unsigned t = 0; t <= Cut; t++)
        for (unsigned flags = 0; flags < 64; flags++) {
            Lease l{};
            assert(l.open(10, t == Wide ? WidePlan : Rotate) && !l.open(9, 0) && !l.open(10, 0));
            l.proposed = flags & 8;
            l.committed = flags & 16;
            l.mask = flags & 7;
            l.spent = flags & 32;
            for (unsigned phase = 0; phase <= Isolated; phase++)
                for (unsigned writer = 0; writer < (phase == Isolated ? 3u : 1u); writer++) {
                    Setup s{10, 0, false, false, Phase(phase), Test(t), writer};
                    unsigned tally[Frames * 256]{};
                    for (s.board = 0; s.board < 3; s.board++) {
                        Queue q{};
                        q.make(s, l);
                        assert(q.used <= (s.board ? 15 : 16) * s.count());
                        for (unsigned i = 0; i < s.count(); i++) {
                            unsigned p = i * (s.board ? 15 : 16);
                            if (s.board) {
                                assert(q.tx[p] == (phase == Isolated ? 0x80000000u : s.number(i)) &&
                                       q.tx[p + 1] == 207);
                                p += 2;
                            }
                            for (unsigned j = 0; j < 256; j++) {
                                unsigned w = j / 32, b = l.owner(s, i, w);
                                if (phase == Play && w && (!l.permits(s) || w % 2))
                                    assert(b == Idle);
                                if (phase == Isolated)
                                    assert(b == Idle || b == writer);
                                unsigned pos = s.board ? j - 40 : j;
                                if (s.board && (j < 40 || j >= 248)) {
                                    assert(b != s.board);
                                    continue;
                                }
                                unsigned k = p + pos / 16;
                                if (k >= q.used)
                                    continue;
                                unsigned v = (q.tx[k] >> (30 - (pos % 16) * 2)) & 3u;
                                assert((v & 1) == unsigned(b == s.board));
                                if (v & 1) {
                                    assert(++tally[i * 256 + j] == 1);
                                    assert(v / 2 == ((l.value(s, i, w, b) >> (31 - j % 32)) & 1u));
                                }
                                ++count;
                            }
                        }
                    }
                }
        }
    printf("validated %u queue positions across choices and local grant states\n", count);
}
