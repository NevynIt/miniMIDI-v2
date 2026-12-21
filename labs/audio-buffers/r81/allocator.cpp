#include "allocate.hpp"
#include <cassert>
#include <cstdio>

int main() {
    unsigned tested = 0;
    for (unsigned gap = 0; gap <= 16; gap++) {
        for (unsigned n = 0; n < 4096; n++) {
            uint8_t counts[] = {uint8_t(n >> 8), uint8_t((n >> 4) & 15), uint8_t(n & 15)};
            unsigned peers = !!counts[1] + !!counts[2], switches = peers ? peers + 1 : 0;
            unsigned sum = counts[0] + counts[1] + counts[2], bits = 16 * (1 + sum) + switches * gap;
            pcm16::Frame frame{};
            bool fits = pcm16::allocate(frame, counts, 3, gap);
            assert(fits == (bits <= 256));
            if (fits) {
                assert(frame.spareBits == 256 - bits && frame.changes == switches);
                assert(frame.channels == sum &&
                       frame.spareStart + frame.spareBits + (peers ? gap : 0) == 256);
            }
            unsigned bound = 16 + 16 * counts[0] + gap;
            frame.spareStart = 0xffff;
            bool encodable = pcm16::allocate(frame, counts, 3, gap, 48);
            assert(encodable == (fits && (!peers || bound >= 48)));
            if (!encodable)
                assert(frame.spareStart == 0xffff);
            ++tested;
        }
    }
    uint8_t counts[16] = {};
    for (unsigned i = 1; i < 16; ++i)
        counts[i] = 1;
    pcm16::Frame frame{};
    assert(pcm16::allocate(frame, counts, 16, 0));
    assert(frame.start[15] == 240 && frame.spareBits == 0 && frame.changes == 16);
    assert(!pcm16::allocate(frame, counts, 16, 1));
    assert(!pcm16::allocate(frame, counts, 16, 0, 48));
    assert(!pcm16::allocate(frame, nullptr, 3, 4));
    assert(!pcm16::allocate(frame, counts, 17, 0));
    assert(!pcm16::allocate(frame, counts, 0, 4));
    assert(!pcm16::allocate(frame, counts, 3, 17));
    printf("%u three-board budgets and follower windows checked\n", tested);
}
