#include "score.hpp"
#include <cstdio>

int main() {
    std::puts("export const studio = [");
    for (unsigned i = 0; i < 8; ++i) {
        const auto m = phrase::event(i);
        std::printf("  {offset:%u, bytes:[%d,%d,%d]},\n",
                    phrase::due(i), m.status, m.key, m.value);
    }
    std::puts("]");
}
