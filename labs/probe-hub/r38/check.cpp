#include "schedule.hpp"
#include <cassert>
#include <cstdio>
using namespace test38;
Schedule all[3];
int main() {
    for (unsigned id = 0; id < 3; ++id)
        assert(all[id].prepare(id));
    for (unsigned i = 0; i < N; ++i) {
        for (unsigned c = 0; c < Channels; ++c) {
            const unsigned id = maps[frames[i].epoch - 1].owner(c);
            const bool silent = id == C && absent(frames[i].n / Frames);
            for (unsigned b = 0; b < 3; ++b) {
                uint32_t pair = all[b].pulses[i * 16 + c];
                for (unsigned j = 0; j < 16; ++j) {
                    assert(((pair >> (2 * j)) & 1) == (b == id && !silent));
                    assert(((pair >> (2 * j + 1)) & 1) ==
                           (b == id && !silent && ((frames[i].word[c] >> j) & 1)));
                }
            }
        }
    }
    printf("R37 grants, stale rejection, absence and %u data/enable pairs OK\n", 256 * N * 3);
}
