#pragma once
#include <cstdint>

namespace r17 {
using U = uint32_t;
struct Host {
    U version, bytes;
    U (*shade)(U amount, U dial);
};
struct Context {
    U *op;         // two triples of phase, increment and gain
    unsigned *env; // 0..2048
    int32_t *sum;  // 32 frames, accumulate
    const Host *host;
    U held, dial;
};
using Entry = void (*)(Context *);
#if defined(__arm__) || defined(__wasm__)
static_assert(sizeof(Host) == 12 && sizeof(Context) == 24);
#endif
} // namespace r17
