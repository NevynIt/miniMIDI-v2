#include "engine.hpp"
// The fused block is compiled in the same TU as voice<2>, giving the compiler
// visibility through the sample call without changing a single lookup or multiply.
#include "../src/native.cpp"

namespace r16 {
using namespace dsp;
__attribute__((noinline)) void fused(Word *op, unsigned &env, bool held, int32_t *sum) {
    for (unsigned j = 0; j < 32; ++j)
        sum[j] += (int(voice<2>(0, op)) * gain(env, held)) >> 11;
}
} // namespace r16
