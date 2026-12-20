#include <cstdio>
#include <cstdlib>
unsigned limit36;
bool six36;
#include "reference.hpp"
using namespace spread;
int main(int argc, char **argv) {
    if (argc != 3)
        return 1;
    limit36 = std::atoi(argv[1]);
    six36 = std::atoi(argv[2]);
    if (limit36 < 1 || limit36 > Voices)
        return 2;
    Score score{};
    score.routes.width = (limit36 + 2) / 3;
    Bank bank{};
    for (unsigned k = 0; k < Slots; k++) {
        int32_t sum[Frames]{};
        if (k >= Hop) {
            auto t = k - Hop;
            score.step(t);
            for (unsigned i = 0; i < limit36; i++)
                bank.one(i, score.routes.slot[i], curve(t), sum);
        }
        for (auto x : sum) {
            auto v = uint16_t(mm::pcm(x));
            putchar(v & 255);
            putchar(v >> 8);
        }
    }
}
