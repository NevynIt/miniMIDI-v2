#include "router.hpp"
#include <cassert>
#include <cstdio>
using namespace bridge;
int main() {
    // Composite UAC2 device with one stereo playback alternate and MIDI.
    constexpr Byte cfg[] = {9, 4, 0, 0, 0,  1,  1, 32,   0,  9,  4, 1, 0, 0,   1,    2, 32, 0, 9,  4,
                            1, 1, 1, 1, 2,  32, 0, 16,   36, 1,  1, 0, 1, 1,   0,    0, 0,  2, 3,  0,
                            0, 0, 0, 6, 36, 2,  1, 2,    16, 7,  5, 1, 5, 196, 0,    1, 9,  4, 2,  0,
                            2, 1, 3, 0, 0,  9,  5, 0x82, 2,  64, 0, 0, 0, 0,   9,    5, 2,  2, 32, 0,
                            0, 0, 0, 9, 4,  2,  1, 1,    1,  3,  2, 0, 7, 5,   0x83, 2, 64, 0, 0};
    Format f;
    auto ep = inspect(cfg, [&](Byte n, Byte, Byte proto, Bytes d) {
        assert(n == 1);
        f.parse(proto, d);
    });
    assert(ep.valid && ep.audio && ep.in == 0x82 && ep.out == 2 && ep.inSize == 64 && ep.outSize == 32);
    assert(f.bytes48() == 192);
    f.parse(0, std::array<Byte, 8>{8, 36, 2, 1, 6, 4, 24, 0});
    assert(f.bytes48() == 1152);
    auto ignore = [](Byte, Byte, Byte, Bytes) {};
    assert(!inspect(Bytes(cfg).first(sizeof cfg - 1), ignore).valid);
    assert(!inspect(std::array<Byte, 2>{0, 4}, ignore).valid);
    Device d[4]{};
    for (auto& v : d) {
        v.ep = ep;
        v.mounted = true;
    }
    d[3].mounted = false;
    route(d, d[0], {0x39, 0x93, 60, 99});
    route(d, d[0], {8, 0x83, 60, 0});
    route(d, d[0], {9, 0x83, 60, 99});
    route(d, d[0], {15, 0xf8, 0, 0});
    assert(!d[0].q.size && !d[3].q.size && d[1].q.size == 2 && d[2].q.size == 2);
    Packet out[16];
    assert(d[1].q.drain(out, 1) == 1 && out[0].header == 9 && out[0].status == 0x93);
    assert(d[1].q.drain(out, 16) == 1 && out[0].status == 0x83);
    for (int i = 0; i < 129; i++)
        d[1].q.push({9, 0x93, 60, 80});
    assert(d[1].q.drops == 1 && d[1].q.drain(out, 16) == 2);
    assert(out[0].a == 64 && out[1].a == 120 && out[0].status == 0xb3);
    puts("Host descriptors, audio sizing, MIDI routing, isolation and overflow passed");
}
