#include "voice.hpp"
namespace atlas {
static constexpr uint32_t lut[] = {
#include "fm.inc"
};
unsigned fixed(unsigned id, Block35 *b) {
    Sample35 dry[48];
    switch (id) {
#define GRAPH(n)                                                                                             \
    case n:                                                                                                  \
        generate<n>(b->op, lut, dry);                                                                        \
        break;
#include "entries.inc"
    default:
        __builtin_trap();
    }
    return shape(b, dry);
}
} // namespace atlas
