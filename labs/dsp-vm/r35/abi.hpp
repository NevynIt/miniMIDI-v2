#pragma once
#include <cstdint>
using Word35 = uint32_t;
using Sample35 = int16_t;
using Operator = Sample35 (*)(Sample35, Word35 *);
struct Block35 {
    Word35 *op; // 21 persistent words, first six used by fm2
    unsigned *env;
    int32_t *sum;
    unsigned held;
    void *workspace; // host-owned, one serial VM at a time
    const void *program;
    Operator kernel;
};
using Entry35 = unsigned (*)(Block35 *);
#define ENTRY(name) extern "C" __attribute__((used, noinline, section(".entry." #name))) unsigned name
extern "C" unsigned envelope(Block35 *, const Sample35 *);
extern "C" unsigned interpret(Block35 *);
extern "C" const Word35 packedLut[256];
