// Link-only RP2350 Arm capacity model. No pin assignments or physical I/O.
// Run the three logical roles together.
#include "concert.hpp"
using namespace concert;
static Node nodes[3];
static Wire lanes[3][Ring];
volatile unsigned result;
int main() {
    constexpr unsigned end = 120 * Second;
    for (unsigned i = 0; i < 3; i++) {
        if (!nodes[i].prepare(Board(i), end))
            return 1;
        for (unsigned j = 0; j < Hop; j++)
            nodes[i].prime(j, lanes[i][j]);
    }
    unsigned sum = 0;
    for (unsigned k = 0; k < end; k++) {
        if (k == 8 * Second)
            nodes[B].request = 1;
        if (k == 70 * Second)
            nodes[C].request = 2;
        for (unsigned i = 0; i < 3; i++)
            nodes[i].process(k, lanes[(i + 1) % 3][k % Ring], lanes[(i + 2) % 3][k % Ring],
                             lanes[i][(k + Hop) % Ring]);
        for (auto sample : nodes[A].take.audio)
            sum = sum * 33 + uint16_t(sample);
    }
    result = sum;
    for (;;) {
    }
}
