#include "abi.hpp"
#include <algorithm>
extern "C" __attribute__((noinline, section(".entry.amp"))) unsigned envelope(Block35 *c,
                                                                              const Sample35 *dry) {
    auto &env = *c->env;
    for (unsigned j = 0; j < 32; j++) {
        env = c->held ? std::min(2048u, env + 32) : env ? env - 1 : 0;
        c->sum[j] += (int(dry[j]) * int(env)) >> 11;
    }
    return 32;
}
