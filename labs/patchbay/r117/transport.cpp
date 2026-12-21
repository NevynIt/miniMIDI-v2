#include "lanes.hpp"
#include <cassert>
#include <cstdio>
// Offline integration with the pinned physical frame codec. No GPIO.
using namespace r117;
using r120::Role;
namespace {
constexpr Boots boot{{301, 402, 517, 616}};
constexpr Cost base{42000, 100000, 400, 900, 2, 4};
constexpr Fit fit{{base, base, base, base}};
constexpr Cue cue{19, 1, 100, boot, {workers, cross}};
void exchange(bool loseC, bool injectPanic) {
    Rack rack(boot);
    assert(rack.stage(cue, 30, fit) == Code::waiting);
    assert(rack.ack(A, respond(cue, A, 301, Code::ok), 31) == Code::waiting);
    const auto plan = lanes::transport(rack.read(), 7, 1);
    r120::Gate gate;
    assert(gate.play(plan));
    r120::Wire out{}, back{};
    for (auto destination : {Role::B, Role::C}) {
        const bool b = destination == Role::B;
        u32 k = b ? 32 : 33;
        out.begin(plan.peer(Role::A), k);
        assert(r120::putMessage(out, lanes::offer(destination, cue)));
        assert(!r120::putMessage(out, lanes::offer(destination, cue)));
        out.seal();
        r120::Input in(&out, plan.peer(Role::A), k);
        Cue got{};
        assert(!lanes::proposal(in, b ? Role::C : Role::B, got));
        assert(lanes::proposal(in, destination, got));
        u8 who = b ? B : C;
        const Vote vote = respond(got, who, boot.id[index(who)], fit.board[index(who)].check());
        back.begin(plan.peer(destination), k + 3);
        auto m = lanes::answer(vote);
        assert(r120::putMessage(back, m));
        back.seal();
        r120::Input wrong(&back, plan.peer(b ? Role::C : Role::B), k + 3);
        assert(lanes::receive(rack, wrong, k + 4) == Code::invalid);
        if (loseC && !b)
            back.set(11, r120::Control, 0xffff);
        r120::Input peer(&back, plan.peer(destination), k + 3);
        auto result = lanes::receive(rack, peer, k + 4);
        assert(result == (loseC && !b ? Code::invalid : Code::waiting));
    }
    // D carries exactly the same payload through a polled mailbox.
    u8 p[wire::voteBytes];
    wire::encode(p, respond(cue, D, 616, Code::ok));
    Vote dv{};
    assert(wire::decode(p, sizeof p, dv));
    assert(rack.ack(D, dv, 64) == (loseC ? Code::waiting : Code::ready));
    assert(rack.begin(99, boot) == (loseC ? Code::waiting : Code::ready));
    assert(rack.begin(100, boot) == (loseC ? Code::missing : Code::applied));
    auto now = lanes::transport(rack.read(), 7, 1);
    out.begin(now.peer(Role::A), 100);
    assert(r120::putMessage(out, lanes::feedback(Role::B, rack.read())));
    out.seal();
    r120::Message m{};
    assert(r120::getMessage({&out, now.peer(Role::A), 100}, Role::B, m));
    State state{};
    assert(m.opcode == lanes::readback && wire::decode(m.payload, m.bytes, state));
    assert(state.revision == (loseC ? 1u : 2u) && state.live.parts == (loseC ? 0 : workers));
    if (loseC) {
        assert(state.fault == C && state.live.lr == straight);
        return;
    }

    r120::Stereo stem{}, dry{}, main{}, print{}, send{}, tmp{};
    dry.pcm[94] = 37;
    dry.pcm[95] = -91;
    stem.pcm[94] = -8128;
    stem.pcm[95] = 4064;
    for (u32 k : {103u, 104u}) {
        out.begin(now.peer(Role::A), k);
        out.seal();
        back.begin(now.peer(Role::C), k, injectPanic);
        if (!injectPanic)
            assert(back.put(r120::Main, stem));
        back.seal();
        if (k == 104)
            back.set(12, 2, 111);
        r120::Input a(&out, now.peer(Role::A), k), b(nullptr, now.peer(Role::B), k),
            c(&back, now.peer(Role::C), k);
        if (!gate.allow(now, a, b, c))
            rack.panic();
        assert(rack.muted() == injectPanic);
        auto v = lanes::read(c, tmp);
        Mix result = mix48(rack, {7, k, 1}, dry.pcm, {}, v, {}, main.pcm, print.pcm, send.pcm);
        if (injectPanic) {
            assert(!result.heard && !main.pcm[94] && !print.pcm[95]);
        } else {
            assert(result.heard == (k == 103 ? A | C : A));
            assert(main.pcm[94] == 37 + (k == 103 ? gain(-8128, 80) : 0));
            assert(print.pcm[95] == main.pcm[94]);
            assert(main.pcm[95] == -91 + (k == 103 ? gain(4064, 80) : 0));
            assert(print.pcm[94] == main.pcm[95]);
        }
    }
}
} // namespace
int main() {
    exchange(false, false);
    exchange(true, false);
    exchange(false, true);
    std::puts("R120 control and stereo passed. Corrupt vote refused, corrupt return silent, Panic latched.");
}
