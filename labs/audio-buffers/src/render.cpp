#include "engine.hpp"
#include <cstdio>
#include <cstdlib>

namespace {
using namespace mm;
static Rig rig;
static Frame recording[Slots * Frames];

#ifndef __EMSCRIPTEN__
// Continuous reference with no packet code, ring history or block scheduler.
// The two delays are array offsets. Only the instrument and score are shared.
static Frame expected[Slots * Frames];
void reference(unsigned lead) {
    Synth synth{};
    const unsigned d = lead + 1;
    Receipt receipts[Slots]{};
    for (unsigned s = 0; s < Slots; s++) {
        const auto batch = schedule(s);
        receipts[s] = synth.apply(s, batch);
        for (unsigned i = 0; i < Frames; i++) {
            const auto v = synth.next();
            if (s + d < Slots)
                expected[(s + d) * Frames + i].dry = v;
            if (s + 2 * d < Slots)
                expected[(s + 2 * d) * Frames + i].bypass = v;
            auto &o = expected[s * Frames + i];
            int past = s >= Delay ? expected[(s - Delay) * Frames + i].bypass : 0;
            o.wet = pcm(o.bypass + past * 9 / 16);
            o.sync = marker(s, i, s >= d ? receipts[s - d] : Receipt{},
                            s >= 2 * d ? receipts[s - 2 * d] : Receipt{});
        }
    }
}
#endif
} // namespace
extern "C" const mm::Frame *render(unsigned lead) {
    if (lead < 1 || lead > Future)
        return nullptr;
    rig.reset(lead);
    for (unsigned i = 0; i < Slots; i++)
        rig.step(recording + i * Frames);
    for (auto &node : rig.nodes) {
        auto &s = node.stats;
        if (s.bad || s.on != sizeof(score) / sizeof(Note) || s.on != s.off || s.held || s.lateOff ||
            s.missingOff)
            return nullptr;
    }
    return recording;
}
#ifndef __EMSCRIPTEN__
int main(int argc, char **argv) {
    if (argc == 2 && !std::strcmp(argv[1], "--score")) {
        std::puts("slot,frame,order,status,key,velocity");
        for (unsigned s = 0; s < Slots; ++s) {
            const auto b = schedule(s);
            for (unsigned i = 0; i < b.count; ++i) {
                const auto m = b.messages[i];
                std::printf("%u,%u,%u,%u,%u,%u\n", s, s * Frames, i, m.status, m.key, m.velocity);
            }
        }
        return 0;
    }
    if (argc != 2) {
        std::fprintf(stderr, "usage: render LEAD > capture.s16le\n");
        return 2;
    }
    const unsigned lead = std::strtoul(argv[1], nullptr, 10);
    if (!render(lead))
        return 2;
    reference(lead);
    for (unsigned i = 0; i < Slots * Frames; i++)
        if (std::memcmp(&recording[i], &expected[i], sizeof(Frame))) {
            std::fprintf(stderr, "first mismatch at frame %u\n", i);
            return 1;
        }
    std::fprintf(stderr, "lead=+%u reference matches all %u frames, %u on/off pairs, 0 held\n", lead,
                 Slots * Frames, rig.nodes[A].stats.on);
    return std::fwrite(recording, sizeof(Frame), Slots * Frames, stdout) == Slots * Frames ? 0 : 1;
}
#endif
