#include "patchbay.hpp"
#include <cassert>
#include <cstdio>
using namespace bridge;
int main() {
    // GridPico app/tests/pico7_two_hub_admission.c, dual-cable class endpoint fixture.
    constexpr Byte cfg[] = {9, 4, 1, 0, 2, 1, 3,   0, 0,  9, 5, 2, 2, 64, 0,  0, 0, 0, 6, 37,
                            1, 2, 1, 5, 9, 5, 129, 2, 64, 0, 0, 0, 0, 6,  37, 1, 2, 3, 7};
    auto p = inspect(cfg, [](Byte, Byte, Byte, Bytes) {});
    Identity apc{0x09e8, 0x004e, 1}, peer{0x1c75, 0x0601, 3};
    assert(Patchbay::verified(apc, p));
    auto bad = p;
    bad.txCables = 1;
    assert(!Patchbay::verified(apc, bad));
    Device d[7]{};
    Patchbay b;
    for (auto& x : d) {
        x.mounted = true;
        x.ep = p;
    }
    assert(b.attach(4, peer, p) == 1 && b.attach(2, apc, p) == 0);
    unsigned played = 0, stopped = 0;
    auto send = [&](Byte part, Packet packet) {
        if (packet.a == 120)
            stopped |= 1u << part;
        else
            played |= 1u << part;
    };
    auto button = [&](Byte note, Byte velocity) { b.receive(d, 2, {25, 144, note, velocity}, send); };
    b.refresh(false);
    Packet tx[16];
    assert(b.leds(tx, 16) == 16 && tx[0].header == 25 && tx[0].status == 0x96);
    assert(b.leds(tx, 16) == 16 && tx[0].a == 0);
    b.delivered(tx, 16);
    assert(b.leds(tx, 16) == 16 && tx[0].a == 16);
    b.delivered(tx, 16);
    assert(b.leds(tx, 16) == 8 && tx[0].b == 9);
    b.delivered(tx, 8);
    assert(!b.leds(tx, 16));
    b.refresh(true);
    assert(b.visible[32] == 21);
    button(33, 127);
    button(33, 127);
    button(33, 0);
    button(34, 127);
    button(34, 0);
    assert(!played && !d[4].q.size);
    b.receive(d, 2, {9, 144, 33, 96}, send);
    assert(played == 6 && d[4].q.size == 1);
    button(32, 127);
    button(32, 0);
    assert(stopped == 2);
    b.detach(d, 4, send);
    b.refresh(true);
    assert(b.visible[34] == 9);
    assert(b.attach(6, peer, p) == 1);
    b.refresh(true);
    assert(b.visible[34] == 21);
    b.receive(d, 2, {9, 144, 62, 86}, send);
    button(39, 127);
    button(39, 0);
    assert(d[6].q.size == 3 && stopped == 6);
    played = 0;
    b.receive(d, 2, {9, 144, 60, 90}, send);
    assert(!played);
    button(98, 127);
    button(33, 127);
    button(33, 0);
    button(98, 0);
    assert(b.slots[1].routes == 3);
    b.receive(d, 6, {9, 144, 60, 100}, send);
    assert(played == 6 && !d[2].q.size);
    b.detach(d, 2, send);
    assert(b.attach(3, apc, p) == 0 && b.slots[0].mute);
    b.refresh(true);
    assert(b.visible[39] == 5 && b.leds(tx, 16) == 16);
    puts("GridPico APC discovery, LED delivery, held edges, routing, mute and reconnect passed");
}
