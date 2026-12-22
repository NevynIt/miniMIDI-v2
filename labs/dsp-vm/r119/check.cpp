#include "alpha.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace r119;
using namespace r120;
constexpr Plan plan{77, 2, 3, {103, 104, 105}};
static bool silent(const Stereo &s) {
    for (auto x : s.pcm)
        if (x)
            return false;
    return true;
}
static void echo() {
    Charlie c;
    Stereo wet;
    for (unsigned room = 0; room <= 1; ++room) {
        assert(c.setRoom(room) && !c.setRoom(2));
        const int d = room ? 9000 : 6000;
        assert(c.tail() == unsigned(2 * d));
        auto input = [](int n, int channel) {
            if (n < 0 || n >= 20000)
                return 0;
            return int((unsigned(n) * 23213 + channel * 17351) & 65535) - 32768;
        };
        for (unsigned k = 0; k < 810; k++) {
            Work x{k, k + 3, {}, {}, true, false};
            for (int i = 0; i < 96; i++)
                x.send.pcm[i] = input(48 * k + i / 2, i % 2);
            assert(c.process48(x, wet));
            for (int i = 0; i < 96; i++) {
                int t = 48 * k + i / 2;
                assert(wet.pcm[i] == input(t - d, i % 2) / 2 + input(t - 2 * d, 1 - i % 2) / 4);
            }
        }
        assert(silent(wet));
        c.reset();
        Work x{0, 3, {}, {}, true, false};
        x.send.pcm[94] = 30000;
        assert(c.process48(x, wet));
        assert(!c.process48(x, wet) && silent(wet)); // duplicate
        for (unsigned k = 2; k < 380; k++)
            assert(c.process48({k, k + 3, {}, {}, true, false}, wet) && silent(wet));
    }
}
static void notes() {
    Bravo b;
    Stereo out;
    Work x{0, 3, {}, {}, false, true};
    auto go = [&]() {
        assert(b.process48(x, out));
        x.notes.count = 0;
        ++x.sourceBlock;
        ++x.targetBlock;
    };
    auto event = [&](uint8_t status, uint8_t key, uint8_t v, uint8_t src = 1, uint32_t lease = 1) {
        assert(x.notes.append({0, src, lease, 3, status, key, v}));
    };
    for (int velocity : {32, 64, 96, 127}) {
        b.reset();
        event(0x90, 69, velocity);
        int last = 0, rising = 0, peak = 0;
        for (int k = 0; k < 1000; k++) {
            go();
            for (unsigned i = 0; i < Frames; i++) {
                int n = out.pcm[i * 2];
                rising += last <= 0 && n > 0;
                last = n;
                if (n > peak)
                    peak = n;
            }
        }
        assert(rising >= 879 && rising <= 881 && peak >= velocity * 32 - 1 && peak <= velocity * 32);
    }
    b.reset();
    event(0x90, 62, 90);
    event(0x91, 62, 91);
    event(0x90, 62, 92, 2);
    event(0xb0, 64, 127);
    event(0x80, 62, 0);
    event(0x91, 62, 0);
    go();
    for (int i = 0; i < 24; i++)
        go();
    assert(b.active() == 2);
    event(0xb0, 64, 0);
    go();
    for (int i = 0; i < 24; i++)
        go();
    assert(b.active() == 1);
    event(0x90, 62, 100, 2, 2);
    event(0x80, 62, 0, 2, 1);
    go();
    assert(b.stale == 1 && b.active() == 1);
    for (int i = 0; i < 4; i++)
        event(0x90, 64 + i, 80);
    go();
    assert(b.active() == 4 && b.steals == 1);
    ++x.notes.loss;
    go();
    assert(b.active() == 0 && silent(out));
    event(0x90, 127, 99);
    go();
    assert(b.aboveBand == 1 && !b.active());
    event(0x90, 62, 90);
    go();
    event(0xb0, 120, 0);
    go();
    assert(!b.active());
}
static void packets() {
    Wire a, b;
    Endpoint<Bravo> node;
    Batch batch;
    Stereo s;
    assert(batch.append({47, 3, 7, 3, 0x90, 62, 120}));
    a.begin(plan.peer(Role::A), 100);
    assert(a.midi(Notes, batch));
    a.seal();
    b.begin(plan.peer(Role::B), 103);
    assert(node.publish(plan, 100, Input(&a, plan.peer(Role::A), 100), b));
    b.seal();
    auto peer = plan.peer(Role::B);
    assert(Input(&b, peer, 103).read(Main, s));
    assert(s.pcm[94] > 0 && s.pcm[94] == s.pcm[95]);
    s.pcm[94] = s.pcm[95] = 0;
    assert(silent(s));
    assert(!node.publish(plan, 100, Input(&a, plan.peer(Role::A), 100), b)); // pair already claimed
    for (unsigned i : {2, 4, 6, 8, 10, 12}) {
        Wire bad = b;
        bad.put32(i, 0, bad.read32(i) - 1);
        bad.seal();
        s.pcm[0] = 1;
        assert(!Input(&bad, peer, 103).read(Main, s) && silent(s));
    }
    b.data[75] ^= 2;
    assert(Input(&b, peer, 103).result == Result::Check);
    b.begin(peer, 104);
    assert(!node.publish(plan, 101, Input(nullptr, plan.peer(Role::A), 101), b));
    assert(!node.worker.active() && !(b.mask() & Wire::PairMask(Main)));
    Gate gate;
    assert(gate.play(plan));
    peer.revision--;
    b.begin(peer, 103, true);
    b.seal();
    Input missing(nullptr, peer, 103);
    assert(!gate.allow(plan, missing, Input(&b, plan.peer(Role::B), 103), missing));
    assert(!gate.allow(plan, missing, missing, missing) && !gate.play(plan));
    auto next = plan;
    next.epoch++;
    assert(gate.play(next));
}
int main() {
    notes();
    echo();
    packets();
    printf("workers ok · Bravo %zu Charlie %zu Alpha %zu bytes · host\n", sizeof(Bravo), sizeof(Charlie),
           sizeof(Alpha));
}
