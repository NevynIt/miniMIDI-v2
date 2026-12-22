// Fixed16. One bit per possible edge between eight adjacent operators.
// Cut an edge and its upstream output becomes another audible carrier.
#pragma once
#include "abi.hpp"
namespace atlas {
inline __attribute__((always_inline)) int oscillator(uint32_t phase,const uint32_t* lut) {
    // R35 256-point signed value / delta pair, rounded 15-bit weight.
    const uint32_t pair=lut[phase>>24];
    return int16_t(pair)+((int16_t(pair>>16)*int((phase>>9)&32767)+16384)>>15);
}
template<unsigned Graph, unsigned N>
inline __attribute__((always_inline)) int chain(Word35* s,const uint32_t* lut,int mod=0) {
    constexpr unsigned ratio[]={1,2,3,5,4,7,6,9};
    constexpr unsigned depth[]={0,9,13,16,11,8,14,10};
    uint32_t phase=s[N];
    s[N]+=s[8]*ratio[N];
    const int value=oscillator(phase+(uint32_t(mod)<<14),lut);
    if constexpr(N==0) return value;
    else if constexpr(Graph & (1u<<(N-1)))
        return chain<Graph,N-1>(s,lut,(value*int(depth[N]))>>4);
    else return (value*int(10-N)>>4)+chain<Graph,N-1>(s,lut);
}
template<unsigned Graph>
inline __attribute__((always_inline)) void generate(Word35* op,const uint32_t* lut,Sample35* dry) {
    for(unsigned n=0;n<op[10];n++)
        dry[n]=int16_t(chain<Graph,7>(op,lut)>>2);
}
inline __attribute__((always_inline)) unsigned shape(Block35* b,const Sample35* dry) {
    auto level=*b->env;
    for(unsigned i=0;i<b->op[10];i++){
        if(b->held) {level+=32; if(level>6144) level=6144;}
        else if(level) --level;
        // Six held voices have headroom even at maximum velocity.
        b->sum[i]+=((int32_t(dry[i])*int(level))>>13)*int(b->op[9])>>10;
    }
    *b->env=level;
    return b->op[10];
}
} // namespace atlas
