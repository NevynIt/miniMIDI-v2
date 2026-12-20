#include "pool.hpp"
#include <emscripten/emscripten.h>
using namespace r35;
alignas(1024) uint8_t r35::arena[Page * Pages];
namespace {
Pool bank;
#include "web-card.inc"
} // namespace
#define API extern "C" EMSCRIPTEN_KEEPALIVE
// The WASM planner can copy and relocate the Arm bytes, but never calls them.
API unsigned init35(unsigned kit) {
    bank = {};
    auto r = bank.open(image, &directory,
                       digest(&directory, 8 + Parts * sizeof(Part) + directory.fixes * sizeof(Fix)), kit);
    if (r != Ok)
        return r;
    if (bank.reserve(9, 3) != Ok || bank.select(15) != Ok)
        return BadImage;
    unsigned left = Pages - 3 - (kit ? 3 : 6);
    for (unsigned i = 10; left; i++) {
        unsigned n = left > 6 ? 6 : left;
        if (bank.reserve(i, n) != Ok)
            return BadImage;
        left -= n;
    }
    for (unsigned i = 9; i < 20; i += 2)
        bank.reserve(i, 0);
    return Ok;
}
API unsigned mask35() { return bank.roots; }
API unsigned link35(unsigned mask) { return bank.select(mask); }
API unsigned compact35() {
    bank.compact();
    return bank.moved;
}
API unsigned patched35() { return bank.patched; }
API unsigned remove35(unsigned id) { return bank.reserve(id, 0); }
API unsigned fill35(unsigned n) {
    if (!n)
        return BadRequest;
    for (unsigned i = Parts; i < Owners; i++)
        if (!bank.live.run[i].pages)
            return bank.reserve(i, n);
    return 7; // No more data descriptors. Free pages may still remain.
}
API int owner35(unsigned page) {
    for (unsigned i = 0; i < Owners; i++) {
        auto run = bank.live.run[i];
        if (page >= run.start && page < run.start + run.pages)
            return i;
    }
    return -1;
}
