#include "model.hpp"
#include "ring.hpp"
#include <cstdio>
#include <cassert>
#include <cstdlib>

using namespace r127;
static void checkMidi() {
    BridgePort a, c;
    assert(a.start(Role::A, 100, Matrix::Straight));
    assert(c.start(Role::C, 100, Matrix::Straight));
    a.source.join(0xffff0000);
    c.source.join(100000);
    Wire aw, cw;
    Stereo s{};
    auto tick = [&](uint32_t k) {
        a.encode(k, aw, s);
        c.encode(k, cw, s);
        assert(a.decode(k, &cw, s) && c.decode(k, &aw, s));
    };
    assert(a.source.push(Role::A, 0, 144, 62, 39));
    assert(c.source.push(Role::C, 47, 144, 62, 99));
    assert(c.source.push(Role::C, 47, 176, 64, 127));
    tick(0);
    assert(a.dest.count == 2 && c.dest.count == 1 && a.dest.pending[0].b == 99 && c.dest.pending[0].b == 39);
    Batch b{};
    assert(Input(&cw, c.plan.peer(Role::C), 0).read(Computer, b));
    assert(b.events[0].offset == 47 && b.events[0].source == 0x30);
    a.dest.drain([](auto) { return false; });
    assert(a.dest.count == 2);
    a.dest.drain([](auto) { return true; });
    c.dest.drain([](auto) { return true; });
    a.source.join(600000);
    c.source.expire(850000);
    tick(1);
    assert(!c.source.joined && a.source.joined);
    assert(a.dest.count == 3 && !c.dest.count && a.dest.pending[0].a == 64 && a.dest.pending[1].a == 123 &&
           a.dest.pending[2].a == 120);
    a.dest.drain([](auto) { return true; });
    a.dest.release();
    assert(!a.dest.count); // no duplicate CC on a later stop
    c.source.join(900000);
    assert(c.source.push(Role::C, 32, 144, 62, 80));
    tick(2);
    a.dest.receive(Role::C, b);
    assert(a.dest.rejects == 1 && a.dest.count == 1 && a.dest.pending[0].b == 80);
    a.dest.drain([](auto) { return true; });
    a.source.expire(600000 + LeaseUs - 1);
    assert(a.source.joined);
    a.source.join(0xffff0000);
    a.source.expire(LeaseUs);
    assert(!a.source.joined);
    for (unsigned j = 0; j < 64; j++)
        assert(c.source.push(Role::C, j % 48, 144, 70, 80));
    assert(!c.source.push(Role::C, 0, 128, 62, 0));
    tick(3);
    assert(a.dest.count == 3 && c.source.queue.dropped == 1 && !c.source.joined);
    c.source.join(0);
    for (unsigned j = 0; j < 9; ++j)
        assert(c.source.push(Role::C, 47, 144, 62, 79));
    tick(4);
    tick(5);
    assert(c.source.queue.spilled == 1);
    Batch spill{};
    assert(Input(&cw, c.plan.peer(Role::C), 5).read(Computer, spill) && spill.count == 1 &&
           spill.events[0].offset == 0);
    assert(!c.source.push(Role::C, 0, 0xF0, 0, 0));
    // Reject malformed source, stale run, sequence, same lane and a bad checksum.
    c.encode(6, cw, s);
    assert(!c.decode(6, &cw, s));
    assert(!a.decode(7, &cw, s));
    cw.data[34] ^= 1;
    s.pcm[1] = 44;
    assert(!a.decode(6, &cw, s) && !s.pcm[1]);
    cw.begin(c.plan.peer(Role::C), 7, true);
    cw.seal();
    assert(!a.decode(7, &cw, s) && a.gate.muted());
    assert(!a.start(Role::A, 100, Matrix::Straight));
    assert(a.start(Role::A, 101, Matrix::Straight));
    c.encode(8, cw, s);
    assert(!a.decode(8, &cw, s));
    assert(c.source.push(Role::C, 1, 144, 72, 100));
    c.encode(9, cw, s);
    BridgePort detached;
    assert(detached.start(Role::A, 100, Matrix::Straight));
    assert(detached.decode(9, &cw, s, false) && !detached.dest.count);
    detached.dest.receive(Role::C, b);
    detached.dest.release();
    assert(!detached.dest.count); // unsent attack is discarded
    Destination slow{};
    slow.receive(Role::C, b);
    slow.drain([](auto) { return true; });
    for (unsigned i = 0; i < 33; ++i)
        slow.receive(Role::C, b);
    assert(slow.drops == 1 && slow.count == 3);
    int allowance = 1;
    slow.drain([&](auto) { return allowance-- > 0; });
    assert(slow.count == 2 && slow.used);
    slow.drain([](auto) { return true; });
    assert(!slow.count && !slow.used);
    printf("No replay into an absent receiver, no stale cleanup, blocked TX overflow recovers after partial "
           "write OK\n");
    printf("MIDI opposite D4 velocity and offset, sustain, lease loss, wrap, stale replay, full queue, "
           "spill, same-lane rejection, Panic, fresh run OK\n");
}
static void faults() {
    Lane lane;
    lane.enable(true);
    int16_t zeros[98]{};
    for (int i = 0; i < 4; i++)
        lane.receive(zeros, 48);
    Stereo s;
    lane.playback(s);
    for (int i = 0; i < 4; i++)
        lane.playback(s);
    assert(!lane.primed && lane.faults == 1 && !s.pcm[0] && lane.feedback == nominal);
    for (int i = 0; i < 9; i++)
        lane.receive(zeros, 48);
    assert(!lane.primed && lane.faults == 2 && !lane.fifo.size);
    lane.receive(zeros, 50);
    assert(lane.faults == 3);
    for (int i = 0; i < 4; i++)
        lane.receive(zeros, 48);
    lane.playback(s);
    assert(lane.primed && lane.primings == 2);
    lane.enable(false);
    assert(!lane.fifo.size && !lane.primed);
    Ring ring{};
    for (uint32_t k = 0; k < 600; k++) {
        Wire probe{}, copy{};
        probe.begin({Role::A, 99, 1, 1, 1}, k);
        probe.seal();
        ring.write(k, probe);
        ring.read(k, copy);
        assert(!memcmp(&probe, &copy, sizeof probe));
    }
    printf("FIFO starvation, overflow, oversized packet, recovery, alternate zero and 600 split DMA ring "
           "copies OK\n");
}
static void sharing() {
    Plan approved{51, 4, 8, {11, 22, 33}};
    for (auto role : {Role::A, Role::C}) {
        BridgePort from, to;
        assert(from.start(role, approved, Matrix::Straight));
        assert(to.start(other(role), approved, Matrix::Swap));
        from.source.join(0);
        assert(from.source.push(role, 47, 0x90, 62, 81));
        Stereo rack{}, send{}, bus{}, got{};
        rack.pcm[0] = 321;
        send.pcm[95] = -666;
        bus.pcm[94] = 1234;
        bus.pcm[95] = -5678;
        Wire w{};
        w.begin(approved.peer(Role::B), 100);
        assert(!from.putSlots(100, w, bus));
        auto old = approved.peer(role);
        --old.revision;
        w.begin(old, 100);
        assert(!from.putSlots(100, w, bus));
        w.begin(approved.peer(role), 100);
        assert(w.put(Main, rack) && w.put(Send, send) && w.midi(Notes, {}));
        assert(!from.putSlots(101, w, bus));
        assert(from.putSlots(100, w, bus));
        assert(!from.putSlots(100, w, bus));
        w.seal();
        Input input(&w, approved.peer(role), 100);
        Batch b{};
        assert(input.read(Main, got) && !memcmp(&got, &rack, sizeof got));
        assert(input.read(Send, got) && !memcmp(&got, &send, sizeof got));
        assert(input.read(Notes, b) && !b.count);
        assert(to.decode(100, &w, got) && got.pcm[94] == -5678 && got.pcm[95] == 1234);
        assert(to.dest.count == 1 && to.dest.pending[0].b == 81);
    }
    puts("A and C shared R120 blocks preserved Main, Send and Notes. Refused wrong writer, revision, "
         "transmission number and duplicate slots.");
}
static void onsetBoundary() {
    BridgePort a, c;
    assert(a.trial(Role::A, 201, 5) && c.trial(Role::C, 201, 5));
    a.source.join(0);
    assert(a.source.push(Role::A, 47, 0x90, 62, 70));
    Wire w{};
    Stereo dry{}, got{};
    dry.pcm[0] = 2345;
    dry.pcm[1] = -4567;
    a.encode(100, w, dry);
    assert(c.decode(100, &w, got) && got.pcm[0] == 2345 && !got.pcm[1] && got.pcm[95] == 16 * (64 + 70));
    a.encode(101, w, {});
    assert(c.decode(101, &w, got) && got.pcm[1] == -12 * (64 + 70) && !got.pcm[23]);
    c.stop();
    assert(c.gate.muted() && !c.rim.level);
    puts(
        "Rim starts at offset 47 without rounding, crosses the block boundary and leaves left click intact.");
}
int main(int argc, char** argv) {
    checkMidi();
    sharing();
    onsetBoundary();
    uint64_t checked = 0;
    faults();
    const unsigned ms = argc > 1 ? unsigned(atoi(argv[1])) : 120000;
    printf("bytes port=%zu lane=%zu wire=%zu per-desk. One desktop test, no hardware.\n", sizeof(BridgePort),
           sizeof(Lane), sizeof(Wire));
    for (int ppm : {0, 100, -100, 300, -300}) {
        for (unsigned m = 0; m < 5; ++m) {
            Model x;
            x.run(Matrix(m), ppm, ms);
            for (auto* d : {&x.a, &x.c}) {
                auto& p = d->p;
                auto& i = p.in;
                auto& o = p.out;
                if (!m)
                    printf("%c period=%+dppm frames=%u lead=%u out=%u..%u in=%u..%u out47/49=%u/%u "
                           "in47/49=%u/%u fbQ16=%+d..%+d faults=%u mismatches=%u\n",
                           p.here == Role::A ? 'A' : 'C', p.here == Role::A ? ppm : -ppm, d->matched,
                           d->skipped, o.low, o.high, i.low, i.high, o.shortPackets, o.longPackets,
                           i.shortPackets, i.longPackets, d->slow, d->fast, i.faults + o.faults, d->errors);
                assert(d->matched >= ms * 48 - 700);
                checked += d->matched;
                assert(!d->errors && !d->forbidden && !d->first && !i.faults && !o.faults && !p.bad &&
                       !p.wrongMidi);
                assert(i.low >= 70 && o.low >= 70 && i.high <= 320 && o.high <= 320);
            }
        }
        if (ppm && ms >= 60000) {
            Model broken;
            broken.run(Matrix::Straight, ppm, ms, false);
            assert(broken.a.first || broken.c.first);
            printf("Ignoring feedback (period A=%+dppm, C opposite) first fault at %u ms on %c\n", ppm,
                   std::max(broken.a.first, broken.c.first), broken.a.first ? 'A' : 'C');
        }
    }
    printf("%u ms per matrix, %llu frames verified in total. ", ms, (unsigned long long)checked);
    printf("5 opposing period cases x 5 matrices x 2 directions, paired PCM16, zero forbidden samples, "
           "errors or discontinuities\n");
}
