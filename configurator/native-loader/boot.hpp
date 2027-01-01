// Fixed flash record produced by the Firmware Designer. All lengths are bytes.
// Validate the whole record before touching the active group or its two mounts.
#pragma once
#include "abi.hpp"
namespace mm {
struct Boot {
    const u8* group;
    const u8* files;
    const u8* commands;
    const u8* media;
    u32 size, mount[2], count, address;
};
inline u32 word(const u8* p) {
    return u32(p[0]) | u32(p[1]) << 8 | u32(p[2]) << 16 | u32(p[3]) << 24;
}
template<class Update>
bool parseBoot(Boot& b, const u8* p, u32 capacity, u32 chip, Update crc, u32 sharedLimit=0) {
    if (capacity < 32 || (word(p) != 0x3142464d && word(p) != 0x3242464d) || word(p+4) != abi) return false;
    const u32 n=word(p+8), f=word(p+12), g=word(p+16), k=word(p+20), dst=word(p+24);
    const u32 limit=sharedLimit?sharedLimit:65536, offset=dst-0x20010000;
    if (limit>520*1024 || n<(sharedLimit?56u:26u) || offset>=limit ||
        (dst&(sharedLimit?1023:2047)) || n>limit-offset || f>2048 || g>2048 || k>64) return false;
    u32 length=n+f+g+8*k+128;
    const u8* media=nullptr;
    if (word(p)==0x3242464d) {
        if (length+32>capacity-32) return false;
        media=p+32+length;
        const u32 size=word(media+4);
        if (word(media)!=0x3153434d || size<2080 || size>capacity-32-length ||
            !word(media+12) || word(media+12)>2880000) return false;
        length+=size;
    }
    if (length>capacity-32 || word(p+32+n-24)!=(sharedLimit?0x53324d4du:0x47324d4du) || p[32+n-16]!=chip ||
        ~crc(crc(~0u,p,28),p+32,length)!=word(p+28)) return false;
    b={p+32,p+32+n,p+32+n+f+g,media,n,{f,g},k,dst};
    return true;
}
}
