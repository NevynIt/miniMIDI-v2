// No RP2040 wiring assumptions on the M33. Link the whole simulated rig in SRAM.
#include "spread.hpp"
using namespace spread;
static Node nodes[3];
static Wire lanes[3][Ring];
volatile unsigned digest;
int main() {
    for (unsigned b = 0; b < 3; ++b) {
        nodes[b].init(b, Split, 16);
        for (unsigned k = 0; k < Hop; ++k)
            nodes[b].prime(k, lanes[b][k]);
    }
    for (unsigned k = 0; k < Slots; ++k)
        for (unsigned b = 0; b < 3; ++b)
            nodes[b].process(k, lanes[(b + 1) % 3][k % Ring], lanes[(b + 2) % 3][k % Ring],
                             lanes[b][(k + Hop) % Ring], [] { return 0u; });
    digest = nodes[0].mix.digest;
    for (;;) {
    }
}
