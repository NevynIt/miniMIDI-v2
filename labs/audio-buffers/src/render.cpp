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
// Replay the *observed* B deadline misses. At +1 the fixture skipped a
// publication on every extended job. Its synth still advanced. Both readers
// encountered an old lane image, detected the wrong slot and took silence.
// The other two leads had no misses. This is not a CPU timing model.
extern "C" const mm::Frame *render(unsigned lead, unsigned stress = 0) {
    if (lead < 1 || lead > Future)
        return nullptr;
    rig.reset(lead);
    const bool misses = stress && lead == 1;
    for (unsigned i = 0; i < Slots; i++) {
        const bool skip = misses && i % 120 == 60;
        auto &target = rig.wire[B][(i + 1 + lead) % DmaSlots];
        Wire prior;
        if (skip)
            prior = target;
        rig.step(recording + i * Frames);
        if (skip)
            target = prior;
    }
    for (auto &node : rig.nodes) {
        auto &s = node.stats;
        if (misses && node.role != B) {
            if (s.bad != 62 || s.held || s.lateOff)
                return nullptr;
        } else if (s.bad || s.on != sizeof(score) / sizeof(Note) || s.on != s.off || s.held || s.lateOff ||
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
    const bool stress = argc == 3 && !std::strcmp(argv[2], "--stress");
    if ((argc != 2 && !stress) || std::strlen(argv[1]) != 1 || argv[1][0] < '1' || argv[1][0] > '3') {
        std::fprintf(stderr, "usage: render LEAD [--stress] > capture.s16le\n");
        return 2;
    }
    const unsigned lead = argv[1][0] - '0';
    if (!render(lead, stress))
        return 2;
    reference(lead);
    unsigned differences = 0;
    for (unsigned i = 0; i < Slots * Frames; i++)
        differences += std::memcmp(&recording[i], &expected[i], sizeof(Frame)) != 0;
    std::fprintf(stderr, "lead=+%u %u/%u frames differ from clean reference, B applied %u pairs, 0 held\n",
                 lead, differences, Slots * Frames, rig.nodes[B].stats.on);
    if ((differences != 0) != (stress && lead == 1))
        return 1;
    return std::fwrite(recording, sizeof(Frame), Slots * Frames, stdout) == Slots * Frames ? 0 : 1;
}
#endif
