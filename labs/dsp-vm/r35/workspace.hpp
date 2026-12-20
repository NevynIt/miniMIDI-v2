#pragma once
#include "dsp/vm.hpp"
namespace dsp {
struct PoolTrial {
    Program program{};
    Sample samples[32]{};
    VM vm{program, samples};
    Native k{};
    unsigned process(Block35 *c, const Instruction *ins, Operator op);
};
} // namespace dsp
