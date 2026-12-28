#pragma once

// Both choices are mandatory for every translation unit in this probe.
#if (defined(Q15) + defined(F32)) != 1
#error "Choose one sample format"
#endif
#if (defined(EACH) + defined(FINAL)) != 1
#error "Choose one output policy"
#endif

#ifdef Q15
using Sample = short;
static_assert(sizeof(Sample) == 2 && __CHAR_BIT__ == 8);
#ifdef EACH
#define MIX mix_q15_each
#else
#define MIX mix_q15_final
#endif
#else
using Sample = float;
static_assert(sizeof(Sample) == 4 && __FLT_MANT_DIG__ == 24 && __FLT_MAX_EXP__ == 128);
#ifdef EACH
#define MIX mix_f32_each
#else
#define MIX mix_f32_final
#endif
#endif

struct Block { Sample data[32]; };
struct Input { Block voice[4]; Sample gain[4]; };
static_assert(sizeof(Block) == 32 * sizeof(Sample));
static_assert(sizeof(Input) == 132 * sizeof(Sample));
extern "C" void MIX(const Input* input, Block* output);
