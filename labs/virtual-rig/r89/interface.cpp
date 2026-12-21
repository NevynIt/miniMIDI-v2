#include "rig.hpp"
#include <new>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
#else
#define API extern "C"
#endif

// No view owns engine memory. The sole writer renders and serializes edits
// at a block boundary. Surface code can copy the report, never a new patch.
using namespace views;
static Rack rack;
static Report state;
static_assert(sizeof(Report) == 98 * sizeof(uint32_t));
static_assert(sizeof(Receipt) == 8 * sizeof(uint32_t));
API int boot() {
    rack.~Rack();
    new (&rack) Rack{};
    return rack.init() ? 0 : 1;
}
API int advance(unsigned frames) { return int(rack.advance(frames)); }
API int edit(unsigned action, unsigned from, unsigned to, uint32_t rev) {
    return int(rack.change(Action(action), from, to, rev));
}
API void gate(int down) { if (!rack.engine.muted()) rack.wantKey = down != 0; }
API void panic(int active) { rack.silence(active != 0); }
API const Report *snapshot() { rack.report(state); return &state; }
API const Receipt *receipts() { return rack.log; }
API const Jack *jacks() { return rack.jack; }
API const char *label(unsigned id) {
    return id < ports ? rack.engine.portInfo(Id(id)).name : nullptr;
}
API unsigned mask(unsigned from, unsigned to) {
    return from < ports && to < ports ? rack.pairMask(Id(from), Id(to)) : 4;
}
API const AudioValue *pcm(unsigned id) {
    return id < ports && rack.engine.portInfo(Id(id)).kind == Kind::audio
        ? rack.engine.block(Id(id)).pcm : nullptr;
}
API unsigned footprint() { return sizeof(rack) + sizeof(state); }
