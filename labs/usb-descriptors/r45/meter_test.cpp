#include "meter.hpp"
#include <cassert>
#include <cstdio>
using namespace r45;
int main() {
    Meter m;
    uint8_t pcm[196]{};
    for (unsigned i = 2040; i < 2048; i++) {
        m.sof(0, i);
        m.pcm(0, pcm, 192, (i - 2039) * 1000);
    }
    Packet a{9, 0x90, 60, 90}, b{8, 0x80, 60, 0};
    assert(!m.key(0, {0x19, 0x90, 7, 5}, 1, 2, 3, true)); // panel cable
    assert(m.key(0, a, 8300, 8310, 8400, true));
    m.sof(0, 0);
    m.pcm(0, pcm, 196, 9000);
    pcm[14] = 1;
    m.sof(0, 1);
    m.pcm(0, pcm, 192, 10000);
    assert(m.ev[0].onset == 10000 && m.ev[0].frame == 3 && !m.ev[0].flags);
    assert(m.key(0, {9, 0x90, 60, 0}, 10400, 10500, 10600, true));
    assert(!m.held && m.pairs == 1 && m.ev[1].mate == 0 && m.ev[0].mate == 1);
    m.key(1, a, 12000, 12001, 12033, true);
    m.sof(1, 3);
    m.pcm(1, pcm, -2, 13000);
    m.sof(1, 4);
    m.pcm(1, pcm, 188, 14000);
    assert(m.ev[2].flags == (Gap | NoSilence) && m.phase[1].gaps() == 2);
    m.key(1, a, 15000, 15001, 15002, true);
    m.key(1, b, 16000, 16001, 16002, true);
    m.key(1, b, 17000, 17001, 17002, true);
    m.key(1, b, 18000, 18001, 18002, true);
    m.finish();
    assert(m.ev[3].flags == (Duplicate | Missing | Overlap | NoSilence));
    assert(!m.held && m.orphan == 1 && m.duplicates == 1 && m.pairs == 3);
    std::puts(
        "C++ meter passed · SOF wrap, R-only onset, short/gap, panel, overlap, orphan and release-zero");
}
