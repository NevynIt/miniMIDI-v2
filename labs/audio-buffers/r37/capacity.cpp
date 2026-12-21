// RP2350 stock SRAM link only. No physical target or pin profile assumed.
#include "lane.hpp"
using namespace lane37;
Node node;
Record traces[Slots];
Wire witness[std::size(windows)];
alignas(8192) Wire traffic[4][Ring];
Wire m;
int main() {
    for (unsigned k = 0; k < Slots; k++) {
        const Wire *inputs[] = {&traffic[1][k % Ring], &traffic[2][k % Ring], &traffic[3][k % Ring]};
        node.step(k, inputs, m, traffic[0][(k + Hop) % Ring], traces[k]);
        for (unsigned j = 0; j < std::size(windows); ++j)
            if (k == windows[j])
                witness[j] = m;
    }
    return node.rejected;
}
