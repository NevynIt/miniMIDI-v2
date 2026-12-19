#include "../src/engine.hpp"
#include <cassert>
#include <cstdio>
using namespace mm;

void rings() {
    Track<8> t;
    static_assert(Track<8>::History == 4 && Track<10>::History == 28 && Track<12>::History == 124 &&
                  Track<14>::History == 508);
    assert(t.at(100) == t.at(108) && t.at(100, -32) == t.at(99));
    t.at(103)[11] = 321;
    for (unsigned now = 101; now <= 107; now++) {
        t.advance(now);
        assert(t.at(103)[11] == 321);
    }
    t.advance(108);
    assert(t.at(103)[11] == 0);
    t.at(8)[0] = 123;
    Sample seq[48];
    t.read(240, seq, 48);
    for (int i = 0; i < 48; i++)
        assert(seq[i] == (i == 16 ? 123 : 0));
    t.advance(400, 200);
    assert(!*t.at(8));
    *t.at(0) = 17;
    t.advance(0xfffffffeu);
    assert(*t.at(0) == 17);
    assert(t.at(UINT32_MAX, 32) == t.at(0));
}
void protocol() {
    Batch b;
    for (unsigned i = 0; i < 8; i++)
        assert(b.append({3, 0x90, uint8_t(50 + i), 127}));
    assert(!b.append({}));
    Wire w{};
    w.midi(b, 150);
    w.seal(A, 150, 2);
    assert(w.valid(A, 150, 2) && !w.valid(B, 150, 2) && !w.valid(A, 151, 2) && !w.valid(A, 150, 1));
    Batch d;
    assert(w.decode(150, d) && d.count == 8);
    for (unsigned i = 0; i < 8; i++)
        assert(d.messages[i].key == 50 + i);
    assert(w.get(8, 0) == 0x0201);
    for (auto &frame : w.data)
        for (auto &word : frame) {
            word ^= 1;
            assert(!w.valid(A, 150, 2));
            word ^= 1;
        }
    w.set(0, 1, 0x4124);
    w.put32(30, 1, w.check(true));
    w.seal(A, 150, 2);
    assert(!w.decode(150, d) && !d.count);
    assert(schedule(3225).count == 2 && schedule(3225).messages[0].release());
}
void packetizer() {
    Capture c{};
    Frame packet[49];
    assert(c.pull(packet) == 48 && !c.started && !c.under);
    unsigned write = 0, read = 0;
    bool shortPacket = false, longPacket = false;
    for (unsigned i = 0; i < 12000; i++) {
        for (unsigned j = 0; j < Frames; ++j)
            c.output()[j].sync = Sample(write++);
        c.publish();
        if (i % 3 != 0 && i >= 6) {
            auto n = c.pull(packet);
            longPacket |= n == 49;
            for (unsigned j = 0; j < n; j++)
                assert(packet[j].sync == Sample(read++));
        }
    }
    assert(!c.over && !c.under && longPacket);
    while (c.started)
        shortPacket |= c.pull(packet) == 47;
    assert(c.under == 1 && shortPacket);
    for (unsigned j = 0; j < 33; j++)
        c.publish();
    assert(c.over == 1);
    c.reset();
    c.head = c.tail = 0xffffffc0;
    for (int i = 0; i < 6; i++)
        c.publish();
    assert(c.size() == 192 && c.pull(packet) == 48 && c.size() == 144);
}
void clockDrift(int ppm) {
    // Independent nominal 1 ms host pulls and a 32-frame producer with
    // fractional drift. Track each sample across both packet and ring edges.
    Capture c{};
    Frame packet[49];
    unsigned produced = 0, consumed = 0, high = 0;
    for (uint64_t ms = 1; ms <= 120000; ++ms) {
        const auto due = ms * 48 * (1000000 + ppm) / 1000000;
        while (produced + Frames <= due) {
            for (unsigned j = 0; j < Frames; ++j)
                c.output()[j].sync = Sample(produced++);
            c.publish();
        }
        if (c.size() > high)
            high = c.size();
        const unsigned n = c.pull(packet);
        if (!c.started) {
            assert(ms < 5);
            continue;
        }
        assert(n >= 47 && n <= 49);
        for (unsigned i = 0; i < n; ++i)
            assert(packet[i].sync == Sample(consumed++));
    }
    assert(!c.under && !c.over && high < 256 && produced - consumed == c.size());
}
void missingRelease() {
    static Rig r;
    r.reset(2);
    CaptureBlock block;
    for (unsigned i = 0; i < 800; i++) {
        if (i == 740)
            r.wire[A][i % DmaSlots].data[0][0] ^= 1;
        r.step(block);
    }
    assert(r.nodes[B].stats.bad == 1 && r.nodes[B].stats.held == 1);
    assert(r.nodes[A].stats.missingOff == 1 && r.nodes[A].stats.lateOff == 0);
    r.reset(1);
    assert(!r.nodes[B].stats.held);
    for (unsigned i = 0; i < Slots; i++) {
        r.step(block);
        if (i == 602)
            assert(block[0].dry && !block[0].wet);
        if (i == 604)
            assert(block[0].bypass == block[0].wet && block[0].wet);
    }
    for (const auto &n : r.nodes)
        assert(!n.stats.bad && !n.stats.held && n.stats.off == 24);
}
int main() {
    rings();
    protocol();
    packetizer();
    clockDrift(-1000);
    clockDrift(1000);
    missingRelease();
    std::printf("ring, wire, clock wrap, USB drift, lost release and restart OK. Node=%zu B Rig=%zu B "
                "Capture=%zu B\n",
                sizeof(Node), sizeof(Rig), sizeof(Capture));
}
