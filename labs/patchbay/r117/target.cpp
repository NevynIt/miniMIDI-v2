// Link probe, no device entry point, pins, OS or heap. The caller owns all buffers.
#include "mix.hpp"
using namespace r117;
#ifdef WORKER
#include "worker.hpp"
static Reservation worker(B, 1, 2);
extern "C" bool stage(const u8 *p, size_t length, u32 block, u32 revision, const Cost &cost,
                      bool available, u8 (&out)[wire::voteBytes]) {
    Cue c{};
    if (!wire::decode(p, length, c))
        return false;
    wire::encode(out, worker.prepare(c, block, revision, cost, available));
    return true;
}
extern "C" Code commit(u32 block, const u8 *in, size_t length, Plan &destination) {
    State s{};
    if (!wire::decode(in, length, s))
        return Code::invalid;
    return worker.resolve(block, s, destination);
}
#else
static Rack rack(Boots{});
extern "C" {
Code stage(const u8 *p, size_t length, u32 block, Boots observed, const Fit &costs) {
    Cue c{};
    rack.observe(observed);
    if (!wire::decode(p, length, c))
        return Code::invalid;
    return rack.stage(c, block, costs);
}
Code reply(const u8 *p, size_t n, u8 who, u32 block) {
    Vote v{};
    if (!wire::decode(p, n, v))
        return Code::invalid;
    return rack.ack(who, v, block);
}
void vote(const Cue &c, u8 who, u32 boot, Code code, u8 (&buffer)[wire::voteBytes]) {
    wire::encode(buffer, respond(c, who, boot, code));
}
void readback(u8 (&buffer)[wire::stateBytes]) { wire::encode(buffer, rack.read()); }
void emergency(bool active) {
    if (active)
        rack.panic();
    else
        rack.resume();
}
Mix render(Time t, Boots observed, const int16_t *dry, const Stem *stems, int16_t *main, int16_t *print,
           int16_t *send) {
    rack.begin(t.block, observed);
    return mix48(rack, t, dry, stems[0], stems[1], stems[2], main, print, send);
}
}
#endif
