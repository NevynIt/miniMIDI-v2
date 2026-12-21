#include "station.hpp"
#include "worker.hpp"
#include <cassert>
#include <cstdio>

using namespace r119;
using namespace r120;
using r117::Code;

// Run the pinned sender vector, including a signed first sample and the
// last frame off. Preserve a bridge pair in C's output on every block.
static void vector() {
    const Plan p{7, 9, 13, {11, 22, 33}};
    Wire wire, ref, tx;
    FILE *f = std::fopen("build-r119/labs/audio-buffers/r120/results/signed.bin", "rb");
    assert(f);
    for (auto w : {&wire, &ref})
        for (auto &d : w->data) {
            d = 0;
            for (int i = 0; i < 4; i++) {
                int x = fgetc(f);
                assert(x != EOF);
                d = d * 256 + x;
            }
        }
    assert(fgetc(f) == EOF);
    fclose(f);
    assert(wire.check() == 0x5208c443);
    Stereo impulse, s;
    assert(Input(&ref, p.peer(Role::C), 103).read(Main, impulse));
    Endpoint<Charlie> c;
    Endpoint<Bravo> b;
    for (unsigned k = 100; k <= 360; k++) {
        if (k != 100) {
            wire.begin(p.peer(Role::A), k);
            assert(wire.put(Send, {}) && wire.midi(Notes, {}));
            wire.seal();
        }
        Input a(&wire, p.peer(Role::A), k);
        tx.begin(p.peer(Role::B), k + 3);
        assert(b.publish(p, k, a, tx));
        tx.seal();
        assert(Input(&tx, p.peer(Role::B), k + 3).read(Main, s));
        if (k == 100)
            assert(s.pcm[0] && s.pcm[94]);
        tx.begin(p.peer(Role::C), k + 3);
        assert(tx.put(Bridge, impulse) && c.publish(p, k, a, tx));
        tx.seal();
        Input wet(&tx, p.peer(Role::C), k + 3);
        assert(wet.read(Bridge, s) && !std::memcmp(&s, &impulse, sizeof s));
        assert(wet.read(Main, s) && wet.origin() == k);
        for (unsigned i = 0; i < 96; i++)
            assert(s.pcm[i] == (k == 225 ? impulse.pcm[i] / 2 : k == 350 ? impulse.pcm[i ^ 1] / 4 : 0));
    }
    assert(!b.worker.active());
}

// Rehearse preparation and voting over slot 12. Deliver the approved state
// explicitly in this simulator. A vote or a tagged audio block cannot grant.
static void approve(bool loseVote) {
    r117::Rack rack(testBoots);
    const r117::Cue cue{1, 1, 64, testBoots, settings()};
    r117::Reservation b(r117::B, 301, 402), c(r117::C, 301, 517);
    auto p = r117::lanes::transport(rack.read(), 42, 1);
    assert(rack.stage(cue, 0, testFit) == Code::waiting);
    assert(rack.ack(r117::A, r117::respond(cue, r117::A, 301, Code::ok), 0) == Code::waiting);
    for (auto role : {Role::B, Role::C}) {
        unsigned k = unsigned(role);
        Wire a, reply;
        a.begin(p.peer(Role::A), k);
        assert(putMessage(a, r117::lanes::offer(role, cue)));
        a.seal();
        r117::Cue received;
        assert(r117::lanes::proposal(Input(&a, p.peer(Role::A), k), role, received));
        auto vote = (role == Role::B ? b : c).prepare(received, k, p.revision, testFit.board[k], true);
        reply.begin(p.peer(role), k + Hop);
        assert(putMessage(reply, r117::lanes::answer(vote)));
        reply.seal();
        if (!loseVote || role == Role::B)
            assert(r117::lanes::receive(rack, Input(&reply, p.peer(role), k + Hop), k + Hop) ==
                   (role == Role::C ? Code::ready : Code::waiting));
    }
    assert(!rack.read().eligible);
    r117::Plan resolved;
    assert(b.resolve(63, rack.read(), resolved) == Code::waiting);
    assert(rack.begin(64, testBoots) == (loseVote ? Code::missing : Code::applied));
    for (auto local : {&b, &c})
        assert(local->resolve(64, rack.read(), resolved) == (loseVote ? Code::refused : Code::applied));
    assert(rack.read().eligible == (loseVote ? 0 : 6));
}
static void reboot(Role role) {
    r117::Rack rack(testBoots);
    auto boots = testBoots;
    assert(fixedCue(rack, {1, 1, 64, boots, settings()}));
    r120::Plan p = r117::lanes::transport(rack.read(), 5, 1);
    Alpha mixer;
    Output out;
    Stereo local, voice, room;
    local.pcm[0] = 50;
    voice.pcm[0] = 127;
    room.pcm[0] = -127;
    for (unsigned k = 100; k < 110; k++) {
        if (k == 102) {
            ++boots.id[unsigned(role)];
            rack.observe(boots);
        }
        if (k == 105)
            assert(fixedCue(rack, {2, 2, 105, boots, settings()}));
        auto now = r117::lanes::transport(rack.read(), 5, 1);
        Wire a, b, c;
        a.begin(now.peer(Role::A), k - 3);
        assert(mixer.publish(rack.read(), now, k - 3, local, {}, a));
        auto &delayed = (k == 102 || k == 109 ? p : now);
        b.begin((role == Role::B ? delayed : now).peer(Role::B), k);
        c.begin((role == Role::C ? delayed : now).peer(Role::C), k);
        assert(b.put(Main, voice) && c.put(Main, room));
        b.seal();
        c.seal();
        mixer.receive(rack, now, k, Input(&b, now.peer(Role::B), k), Input(&c, now.peer(Role::C), k), out);
        // No new return until the new source boundary has cleared the hop.
        const bool accepted = k < 102 || k == 108, other = k < 105 || k >= 108;
        const bool hearB = role == Role::B ? accepted : other, hearC = role == Role::C ? accepted : other;
        assert(out.main.pcm[0] == 50 + 64 * int(hearB) - 80 * int(hearC));
        assert(out.report.heard == (1 + 2 * hearB + 4 * hearC));
    }
    rack.panic();
    Input none(nullptr, p.peer(Role::B), 110);
    mixer.receive(rack, p, 110, none, none, out);
    assert(!out.dryValid && !out.main.pcm[0]);
    rack.resume();
    assert(rack.read().eligible == 0);
}
int main() {
    vector();
    approve(true);
    approve(false);
    reboot(Role::B);
    reboot(Role::C);
    puts("A100 signed fixture · C228 + C353 · independent Bridge · missing vote · reboot/rejoin · Panic OK");
}
