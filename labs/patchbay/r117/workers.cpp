// Emit reproducible datagrams for an integration that can be interrupted
// at any point in prepare. No synthesis or physical link is needed here.
#include "worker.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace r117;

namespace {
constexpr Boots boot{{301, 402, 517, 616}};
constexpr Cost ample{32000, 64000, 600, 900, 2, 3};
constexpr Fit fit{{ample, ample, ample, ample}};
constexpr Cue q{1, 1, 400, boot, {14, cross, A, 64, 96, 80, 96, 1}};
template <size_t N>
void trace(const char *test, u32 block, u8 bit, const char *event, const u8 (&data)[N], Code outcome) {
    std::printf("%s,%u,%u,%u,%s,%s,", test, unsigned(block), unsigned(block * 48), bit, event, name(outcome));
    for (auto byte : data)
        std::printf("%02x", byte);
    std::puts("");
}

void example(const char *test, u8 lose, u8 refuse, u8 restart) {
    Rack alpha(boot);
    Reservation slots[] = {{A, 301, 301}, {B, 301, 402}, {C, 301, 517}, {D, 301, 616}};
    u8 p[wire::cueBytes], r[wire::voteBytes], feedback[wire::stateBytes];
    wire::encode(p, q);
    auto code = alpha.stage(q, 0, fit);
    trace(test, 0, A, "cue", p, code);
    for (unsigned i = 0; i < 4; i++) {
        const u32 now = 80 * (i + 1);
        const u8 bit = 1 << i;
        Cue c{};
        assert(wire::decode(p, sizeof p, c));
        auto cost = ample;
        if (bit == refuse)
            cost.worstUs = 988;
        auto raw = slots[i].prepare(c, now, 1, cost, true);
        assert(raw.decision == (bit == refuse ? Code::cpu : Code::ok));
        wire::encode(r, raw);
        Vote reply{};
        assert(wire::decode(r, sizeof r, reply));
        if (bit != lose)
            alpha.ack(bit, reply, now);
        trace(test, now, bit, bit == lose ? "withheld" : "vote", r, alpha.read().result);
    }
    const bool success = !(lose | refuse | restart);
    auto observed = boot;
    if (restart)
        ++observed.id[index(restart)];
    Plan applied[4]{};
    for (auto &slot : slots)
        if (slot.waiting()) {
            Plan before{};
            assert(slot.resolve(399, alpha.read(), before) == Code::waiting && before.parts == 0);
        }
    assert(alpha.read().revision == 1);
    wire::encode(feedback, alpha.read());
    trace(test, 399, A, "staged", feedback, alpha.read().result);
    const auto decision = alpha.begin(400, observed);
    assert(decision == (success  ? Code::applied
                        : lose   ? Code::missing
                        : refuse ? Code::refused
                                 : Code::reboot));
    wire::encode(feedback, alpha.read());
    trace(test, 400, A, "decision", feedback, decision);
    for (unsigned i = 0; i < 4; i++) {
        State approved{};
        assert(wire::decode(feedback, sizeof feedback, approved));
        assert((slots[i].resolve(400, approved, applied[i]) == Code::applied) == success);
        assert(applied[i].parts == (success ? 14 : 0));
        assert(!slots[i].waiting());
        assert(slots[i].resolve(400, approved, applied[i]) == Code::stale);
    }
}

void peerFaults() {
    Rack alpha(boot);
    alpha.stage(q, 0, fit);
    for (u8 bit : {A, B, C, D}) {
        auto wrong = Reservation(bit, 301, 1234);
        assert(wrong.prepare(q, 0, 1, ample, true).decision == Code::reboot);
        auto slot = Reservation(bit, 301, boot.id[index(bit)]);
        assert(slot.prepare(q, 1, 1, ample, false).decision == Code::unavailable);
        assert(slot.prepare(q, 1, 2, ample, true).decision == Code::stale);
        assert(slot.prepare(q, 400, 1, ample, true).decision == Code::late);
        auto v = slot.prepare(q, 1, 1, ample, true);
        assert(v.decision == Code::ok);
        assert(slot.prepare(q, 1, 1, ample, true).decision == Code::ok);
        Cue conflict = q;
        conflict.plan.wet++;
        assert(slot.prepare(conflict, 1, 1, ample, true).decision == Code::conflict);
        conflict.id++;
        assert(slot.prepare(conflict, 1, 1, ample, true).decision == Code::busy);
        alpha.ack(bit, v, 2);
    }
    auto ready = alpha.read();
    assert(ready.result == Code::ready);
    assert(alpha.begin(400, boot) == Code::applied);
    auto committed = alpha.read();
    for (u8 bit : {A, B, C, D}) {
        for (int mode = 0; mode < 7; mode++) {
            auto slot = Reservation(bit, 301, boot.id[index(bit)]);
            assert(slot.prepare(q, 1, 1, ample, true).decision == Code::ok);
            State bad = committed;
            if (mode == 0)
                bad = ready;
            if (mode == 1)
                bad.revision--;
            if (mode == 2)
                ++bad.boot.id[2];
            if (mode == 3)
                bad.got ^= C;
            if (mode == 4)
                ++bad.live.voice;
            if (mode == 5)
                ++bad.appliedId;
            Plan target{};
            assert(slot.resolve(mode == 6 ? 401 : 400, bad, target) != Code::applied);
            assert(target.parts == 0 && !slot.waiting());
        }
    }
}
} // namespace
int main() {
    std::puts("case,block,frame,boardBit,event,alphaStatus,hex");
    example("unanimous", 0, 0, 0);
    example("missing-A", A, 0, 0);
    example("missing-B", B, 0, 0);
    example("missing-C", C, 0, 0);
    example("missing-D", D, 0, 0);
    example("overload", 0, C, 0);
    example("reboot", 0, 0, C);
    peerFaults();
}
