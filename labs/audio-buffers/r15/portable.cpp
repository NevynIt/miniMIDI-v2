#define TAPE_CORE_ONLY
#include "fixtures.hpp"
#include "signal.hpp"

using namespace tape;
static_assert(sizeof(Request) == 2060 && sizeof(Write) == 2052);
static_assert(sizeof(Inputs) + 3 * sizeof(Audio) == 11520);
static_assert(sizeof(Controls) == 88 && sizeof(Table) == 1024);

// Compile the same 32-frame operation, tag lookup and integrity check on
// both Arm profiles. No startup code, device dependencies or flash images.
extern "C" Word tapeSlot(const Inputs &in, const Stereo *dry, Stereo *out, Stereo *recorded, Head h,
                         Word offset, Word tick) {
    Effect{h, curve}.slot(in, dry, out, recorded, offset, (tick % Echo) * Frames + offset);
    return wanted(h, Echo, tick, h == Head::Forward ? 0 : 1);
}
extern "C" Check validatePage(const Page &p, Word length, Word serial) { return p.check(length, serial); }

#ifdef __EMSCRIPTEN__
#include <cstdio>
// Offline, no audio endpoint. Re-run the exact 91 seconds in a resident
// ring and smaller three-turn cases using WASM linear memory.
static Audio resident[Echo];
static void run(Word length, Word ticks, Head head, bool echo) {
    std::memset(resident, 0, sizeof resident);
    Word crc = ~0u;
    Inputs in{};
    Source source;
    Audio live{}, out{};
    for (Word tick = 0; tick < ticks; ++tick) {
        for (Word i = 0; i < lanes(head); ++i)
            in.data[i] = resident[wanted(head, length, tick, i) % length];
        source.render(live, tick, length, echo);
        for (Word j = 0; j < Frames; j += mm::Frames)
            Effect{head, curve}.slot(in, live.samples + j, out.samples + j,
                                     resident[tick % length].samples + j, j, (tick % length) * Frames + j);
        crc = update(crc, &out, sizeof out);
    }
    std::printf("%u\n", unsigned(~crc));
}
int main() {
    run(32, 96, Head::Reverse, false);
    run(128, 384, Head::Reverse, false);
    run(Echo, Echo * 3 + 100, Head::Forward, true);
    run(Echo, Echo * 2 + 100, Head::Reverse, false);
}
#endif
