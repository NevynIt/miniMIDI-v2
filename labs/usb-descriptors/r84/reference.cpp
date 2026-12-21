#include "player.hpp"
#include <cstdio>
int main() {
    Player player{};
    for (int block = 0; block < 16384; ++block) {
        int16_t pcm[96];
        player.render(pcm);
        if (std::fwrite(pcm, sizeof pcm, 1, stdout) != 1)
            return 1;
    }
}
