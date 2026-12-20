// Unpaced, all paths, including the prefixes where the device ran out of time.
#include "trial.hpp"
#include <cstdio>
#include <cstdlib>

int main(int argc, char **argv) {
    if (argc != 5)
        return 2;
    r16::limit = std::atoi(argv[1]);
    unsigned width = (r16::limit + 2) / 3;
    if (width < 1 || width > spread::PerLane ||
        !r16::select(std::atoi(argv[2]), std::atoi(argv[3]), std::atoi(argv[4])))
        return 2;
    spread::Node node{};
    spread::Wire nothing{}, staging{};
    node.init(0, spread::Solo, width);
    for (unsigned k = 0; k < spread::Hop; ++k)
        node.prime(k, staging);
    for (unsigned k = 0; k < spread::Slots; ++k) {
        node.process(k, nothing, nothing, staging, [] { return 0u; });
        if (!r16::good() || std::fwrite(node.out, sizeof(node.out), 1, stdout) != 1)
            return 3;
    }
    return node.bank.peak != r16::limit;
}
