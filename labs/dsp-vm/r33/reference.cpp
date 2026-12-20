// Independent of the staging ring and CDC firmware. Render R22 directly from the
// unpacketized score, matching its three-slot offset and saturating wide sum.
#include "spread.hpp"
#include <cstdio>
#include <cstdlib>
using namespace spread;
int main(int argc, char **argv) {
    unsigned width = argc == 2 ? std::atoi(argv[1]) : 0;
    if (width < 6 || width > PerLane)
        return 2;
    Score score{};
    score.routes.width = width;
    Bank bank{};
    for (unsigned k = 0; k < Slots; ++k) {
        int32_t sum[Frames]{};
        if (k >= Hop) {
            const auto t = k - Hop;
            score.step(t);
            for (unsigned i = 0; i < width * 3; ++i)
                bank.one(i, score.routes.slot[i], curve(t), sum);
        }
        for (auto x : sum) {
            auto sample = uint16_t(mm::pcm(x));
            putchar(sample & 255);
            putchar(sample >> 8);
        }
    }
}
