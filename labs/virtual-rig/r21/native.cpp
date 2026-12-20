#include "peer.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
using namespace rehearsal;
static Peer peers[3];
static Wire bus[3][DmaSlots];
static Sample mix[Slots * Frames];

// Independent native driver. The stream is little-endian R02 interleaved
// followed by the selected mono return. Used in pipes only.
int main(int argc, char **argv) {
    if (argc != 8)
        return 2;
    const unsigned lead = std::atoi(argv[1]);
    const auto fault = Fault(std::atoi(argv[2]));
    const unsigned tabs = std::atoi(argv[3]);
    if (lead < 1 || lead > Future || fault > Stale || tabs > 1)
        return 2;
    auto boot = [&](unsigned id) {
        const unsigned queue = std::atoi(argv[4 + id]);
        const unsigned block = std::atoi(argv[7]);
        assert(queue <= 1800 && block <= 600);
        peers[id] = {};
        peers[id].start(Board(id), lead, fault, tabs, queue, block);
    };
    for (unsigned id = 0; id < 3; ++id) {
        boot(id);
        for (unsigned k = 0; k <= lead; ++k) {
            peers[id].prime(k);
            bus[id][k] = peers[id].tx;
        }
    }
    for (unsigned k = 0; k < Slots; ++k) {
        const unsigned target = k + lead + 1;
        if (target == Cut && lost(fault) != A)
            boot(lost(fault));
        for (int id = 2; id >= 0; --id) {
            auto &p = peers[id];
            p.rx[0] = bus[(id + 1) % 3][k % DmaSlots];
            p.rx[1] = bus[(id + 2) % 3][k % DmaSlots];
            if (p.step(k))
                bus[id][target % DmaSlots] = p.tx;
        }
        if (std::fwrite(peers[A].taps, sizeof(CaptureBlock), 1, stdout) != 1)
            return 1;
        std::memcpy(mix + k * Frames, peers[A].selected, sizeof(Block));
    }
    return std::fwrite(mix, sizeof mix, 1, stdout) == 1 ? 0 : 1;
}
