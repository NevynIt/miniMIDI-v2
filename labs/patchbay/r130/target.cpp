// Compile just the optional R123 calls, separate from the desktop fixture.
#include "reflections.hpp"
using namespace r130;
#ifdef WORKER_C
bool atCharlie(const Input &a, Wire &c, bool bypass) {
    return attach(a,c,bypass);
}
#else
Print monitor;
Status atAlpha(const r117::Rack &rack, const r120::Plan &plan, uint32_t k, const Input &b,
               const Input &c, const r119::Output &audio, Mode mode, uint8_t level) {
    return read(rack,plan,k,b,c,audio,mode,monitor,level);
}
bool midSide(int16_t backing, int16_t halo, int16_t &l, int16_t &r, int16_t &mid, int16_t &answer) {
    bool ok=encode(backing,halo,l,r);
    mid=mono(l,r);
    answer=side(l,r);
    return ok;
}
#endif
