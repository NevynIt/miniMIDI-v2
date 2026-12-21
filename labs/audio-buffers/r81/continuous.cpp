#include <initializer_list>
#include "stream.hpp"
#include <cassert>
#include <cstdio>
using namespace continuous;
int main() {
    unsigned checks = 0;
    for (unsigned id = 1000; id <= 1000 + sizeof(grouped::maps) / sizeof(grouped::maps[0]) - 1; id++) {
        unsigned width = compact(id) ? 16 : 32;
        Lease l{id, grouped::offer(id), 7, true, true, false};
        Setup s{id, 0, false, false, Play};
        uint32_t head[384]{};
        for (bool separate : {false, true}) {
            s.separate = separate;
            // Decode each board's TX pairs independently into one wire image.
            uint32_t raw[Period][32]{};
            unsigned owners[Period][256]{};
            for (s.board = 0; s.board < 3; ++s.board) {
                prepare(s, l);
                for (unsigned f = 0; f < Period; f++) {
                    auto *tx = buf.tx[f];
                    if (s.board)
                        assert(tx[0] == number(id, f) && !tx[1] && tx[2] == 207);
                    for (unsigned j = s.board ? 48 : width; j < 256; j++) {
                        unsigned v = (tx[j / 16] >> (30 - 2 * (j % 16))) & 3u;
                        if (!(v & 1))
                            continue;
                        assert(!owners[f][j]++);
                        raw[f][j / 8] |= (v >> 1) << (28 - 4 * (j % 8) + (separate ? s.board : 0));
                    }
                }
            }
            s.board = A;
            prepare(s, l);
            for (unsigned f = 0; f < log.frames; f++) {
                auto *r = buf.rx[f % Ring];
                uint32_t n = 0;
                for (unsigned i = 0; i < width; ++i) {
                    unsigned v = (buf.tx[f % Ring][i / 16] >> (30 - 2 * (i % 16))) & 3u;
                    assert(v & 1);
                    n = n * 2 + (v >> 1);
                }
                assert(n == number(id, f));
                for (unsigned j = 0; j < width / 8; j++)
                    r[j] = scatter[(n >> (width - 8 - 8 * j)) & 255u];
                for (unsigned j = width / 8; j < 32; j++)
                    r[j] = raw[f % Period][j];
                service(s, f + 1, f, head);
                assert(log.checked == f + 1 && !log.errors);
                ++checks;
            }
            prepare(s, l);
            buf.rx[0][0] = ~scatter[number(id, 0) >> (width - 8)];
            service(s, 1, 1, head);
            assert(log.errors == 1);
            prepare(s, l);
            service(s, Ring, 1, head);
            assert(log.errors == 2);
        }
    }
    printf("%u synthetic frames verified, stale number and overrun rejected\n", checks);
}
