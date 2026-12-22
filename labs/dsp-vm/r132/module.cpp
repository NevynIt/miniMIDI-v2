// Only the pack builder compiles this file. Never link it into the player.
#include "voice.hpp"
extern "C" const Word35 packedLut[256]={
#include "fm.inc"
};
extern "C" __attribute__((noinline,section(".gain"))) unsigned envelope(Block35* b,const Sample35* dry) {
    return atlas::shape(b,dry);
}
#define GRAPH(n) extern "C" __attribute__((used,noinline,section(".graph" #n))) unsigned program##n(Block35* b) { \
    Sample35 dry[48]; atlas::generate<n>(b->op,packedLut,dry); return envelope(b,dry); }
#include "entries.inc"
