#include "abi.hpp"
#include "math35.hpp"
// Both the native block and Op::native in the guest VM use the very same operator.
extern "C" __attribute__((noinline, noclone)) Sample35 OP(Sample35 x, Word35 *op) {
    return dsp::voice<ALGO>(x, op);
}
ENTRY(ENTRY_NAME)(Block35 *c) {
    Sample35 dry[32];
    for (auto &x : dry)
        x = OP(0, c->op);
    return envelope(c, dry);
}
