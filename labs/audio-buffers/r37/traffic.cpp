// Extract A's actual scheduled events and control words, and B's PCM oracle,
// from the first five seconds of the verified R29 concert replay.
#include "concert.hpp"
#include <cassert>
#include <cstdio>
using namespace concert;
Node nodes[3];
Wire lanes[3][Ring];
int main() {
    for (unsigned i = 0; i < 3; ++i) {
        assert(nodes[i].prepare(Board(i), 180000));
        for (unsigned j = 0; j < Hop; ++j)
            nodes[i].prime(j, lanes[i][j]);
    }
    for (unsigned k = 0; k < Slots; ++k) {
        for (unsigned index : {A, B})
            assert(std::fwrite(&lanes[index][k % Ring], sizeof(Wire), 1, stdout) == 1);
        for (unsigned i = 0; i < 3; ++i)
            nodes[i].process(k, lanes[(i + 1) % 3][k % Ring], lanes[(i + 2) % 3][k % Ring],
                             lanes[i][(k + Hop) % Ring]);
    }
}
