#pragma once
#include "lane.hpp"

namespace test38 {
using namespace lane37;
struct Frame {
    unsigned n, epoch;
    uint16_t word[16];
};
struct Offer {
    unsigned slot;
    uint16_t word[32];
};
#include "fixture.inc"
constexpr unsigned N = std::size(frames), Capture = 115200;
static_assert(N == 44 && std::size(offers) == 8);

// One finite, non-circular TX buffer. PIO pulls the data bit and then
// its direction. Zero data is independent of permission to drive it.
inline uint32_t encode(uint16_t word, bool owns) {
    uint32_t x = word;
    x = (x | (x << 8)) & 0x00ff00ff;
    x = (x | (x << 4)) & 0x0f0f0f0f;
    x = (x | (x << 2)) & 0x33333333;
    x = (x | (x << 1)) & 0x55555555;
    return owns ? (x << 1) | 0x55555555u : 0;
}
struct Schedule {
    uint32_t data[N * 8], pulses[N * 16];
    unsigned accepted, stale;
    bool prepare(unsigned board) {
        Allocation a;
        accepted = stale = 0;
        unsigned offer = 0;
        // Apply the original complete management words in slot order.
        // Only the transmitted payloads are shortened to the selected frames.
        unsigned i = 0;
        for (unsigned k = 0; k < Slots; ++k) {
            a.advance(k);
            if (offer < std::size(offers) && k == offers[offer].slot) {
                Wire w{};
                for (unsigned j = 0; j < Frames; ++j)
                    w.set(j, 0, offers[offer].word[j]);
                unsigned flag = a.receive(k, w);
                if (flag == Accepted && k != Stale)
                    ++accepted;
                else if (flag == Rejected && k == Stale && !a.pending.epoch)
                    ++stale;
                else
                    return false;
                ++offer;
            }
            while (i < N && frames[i].n / Frames == k) {
                if (a.active.epoch != frames[i].epoch || !a.at(k))
                    return false;
                for (unsigned ch = 0; ch < Channels; ++ch) {
                    const bool own = board == a.active.owner(ch) && !(board == C && absent(k));
                    const uint16_t value = own ? frames[i].word[ch] : 0;
                    auto &word = data[i * 8 + ch / 2];
                    if (ch % 2 == 0)
                        word = uint32_t(value) << 16;
                    else
                        word |= value;
                    pulses[i * 16 + ch] = encode(value, own);
                }
                ++i;
            }
        }
        return accepted == 7 && stale == 1 && i == N;
    }
};
} // namespace test38
