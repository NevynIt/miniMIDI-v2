#pragma once
#include "dsp/vm.hpp"

namespace r16 {
inline unsigned limit = 48;
enum Engine { Script, Pair, Chain, Direct, Fused };
bool select(unsigned engine, bool flashText, bool flashProgram);
bool good();
void render(dsp::Word *op, unsigned &env, bool held, int32_t *sum);
inline int gain(unsigned &env, bool held) {
    env = held ? std::min(2048u, env + 32) : env ? env - 1 : 0;
    return int(env);
}
void fused(dsp::Word *, unsigned &, bool, int32_t *);
} // namespace r16
