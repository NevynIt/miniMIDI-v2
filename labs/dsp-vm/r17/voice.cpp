// One entry point. No constructors, allocator, retained pointers or host symbols.
#include "abi.hpp"
#include "fm2.hpp"
using namespace r17;

extern "C" __attribute__((section(".text.entry"), used, noinline)) void play(Context *c) {
#if defined(STALL_TEST)
    for (;;)
        __asm volatile("nop");
#else
    auto *op = c->op;
    auto &env = *c->env;
#if defined(HELPER)
    const auto saved = op[5];
    op[5] = c->host->shade(saved, c->dial);
#endif
    for (unsigned j = 0; j < 32; ++j) {
        env = c->held ? std::min(2048u, env + 32) : env ? env - 1 : 0;
        c->sum[j] += (int(dsp::voice<2>(0, op)) * int(env)) >> 11;
    }
#if defined(HELPER)
    op[5] = saved;
#endif
#endif
}
