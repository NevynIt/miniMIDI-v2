#pragma once
#include "mini/sequencer.hpp"
namespace mini::demo {
constexpr int pitch[tracks] = {36, 38, 42, 50, 36, 60, 55, 72};
void load(Sequencer &, int song = 1, uint32_t seed = 71);
void vary(Sequencer &, Target, uint32_t seed);
} // namespace mini::demo
