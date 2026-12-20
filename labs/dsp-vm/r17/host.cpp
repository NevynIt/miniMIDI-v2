#include "score.hpp"
#include "program.hpp"
#include <cstdlib>
#include <cstdio>
int main(int argc, char **argv) {
    if (argc != 3)
        return 1;
    unsigned n = std::atoi(argv[1]), mode = std::atoi(argv[2]);
    r17::Program p;
    if (n < 18 || n > 48 || n % 3 || !p.begin(mode))
        return 2;
    spread::Node node{};
    spread::Wire nothing{}, staging{};
    node.init(0, spread::Solo, n / 3);
    for (unsigned k = 0; k < spread::Hop; k++)
        node.prime(k, staging);
    for (unsigned k = 0; k < spread::Slots; k++) {
        p.tick(k);
        node.process(k, nothing, nothing, staging, [] { return 0u; });
        if (!p.ok || std::fwrite(node.out, sizeof node.out, 1, stdout) != 1)
            return 3;
    }
    return node.bank.peak != n ||
           p.refused != (mode == r17::Reject ? 6u
                         : mode == r17::Miss ? 1u
                                             : 0u) ||
           p.changes != ((mode == r17::Swap || mode == r17::Seam) ? 4u : 0u);
}
