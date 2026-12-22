#include "drift.hpp"
#include <cassert>
#include <cstdio>

using namespace r120;

// Deterministic clock experiment, no USB implementation. One service per
// host millisecond, TDM remains fixed. Playback honors each integer request
// four polls later. Capture chooses its packet now.
struct Stream {
    Elastic q{};
    uint32_t src = 0, dst = 0;
    unsigned history[4]{48, 48, 48, 48}, polls = 0, small = 0, large = 0;
    static int16_t marker(unsigned seq, unsigned ch) {
        return int16_t(uint16_t(seq * (ch ? 49391 : 6089) + (ch ? 79 : 31)));
    }
    bool write(unsigned n) {
        int16_t block[98];
        assert(n <= 49);
        for (unsigned j = 0; j < n; ++j, ++src)
            for (unsigned ch = 0; ch < 2; ++ch)
                block[j * 2 + ch] = marker(src, ch);
        return q.write(block, n);
    }
    bool read(unsigned n) {
        int16_t block[98];
        assert(n <= 49);
        if (!q.read(block, n)) {
            for (unsigned j = 0; j < 2 * n; ++j)
                assert(!block[j]);
            return false;
        }
        for (unsigned j = 0; j < n; ++j, ++dst)
            for (unsigned ch = 0; ch < 2; ++ch)
                assert(block[j * 2 + ch] == marker(dst, ch));
        return true;
    }
    Stream() {
        for (unsigned i = 0; i < 4; ++i)
            assert(write(Frames));
    }
    bool host(bool capture, bool adaptive) {
        unsigned n = adaptive ? q.packet(capture) : 48;
        if (!capture) {
            unsigned &delayed = history[polls % 4];
            unsigned desired = n;
            n = delayed;
            delayed = desired;
        }
        ++polls;
        small += n == 47;
        large += n == 49;
        return capture ? read(n) : write(n);
    }
};

unsigned simulate(int ppm, bool adaptive, unsigned duration) {
    Stream play, rec;
    unsigned phase = 500000;
    for (unsigned t = 1; t <= duration; ++t) {
        if (!play.read(48) || !rec.write(48))
            return t;
        phase += unsigned(1000000 + ppm);
        while (phase >= 1000000) {
            phase -= 1000000;
            if (!play.host(false, adaptive) || !rec.host(true, adaptive))
                return t;
        }
    }
    for (auto *s : {&play, &rec}) {
        assert(!s->q.under && !s->q.over && s->src - s->dst == s->q.size);
        assert(s->q.low >= 48 && s->q.high <= 336);
        if (!ppm)
            assert(!s->small && !s->large);
    }
    std::printf("ppm=%+d ms=%u polls=%u play=%u..%u capture=%u..%u n47/49=%u/%u,%u/%u\n", ppm,
                duration, play.polls, play.q.low, play.q.high, rec.q.low, rec.q.high, play.small,
                play.large, rec.small, rec.large);
    return 0;
}

int main() {
    for (int ppm : {0, -100, 100, -300, 300, -600, 600}) {
        if (ppm) {
            auto stop = simulate(ppm, false, 120000);
            assert(stop > 0);
            std::printf("fixed48 first FIFO fault at %u ms, ", stop);
        }
        assert(!simulate(ppm, true, 120000));
    }
    Stream q;
    q.q.flush();
    assert(!q.read(48) && q.q.under == 1 && q.q.size == 0);
    int16_t both[98]{};
    for (int n = 0; n < 8; ++n)
        assert(q.q.write(both, 48));
    assert(!q.q.write(both, 1) && q.q.over == 1 && q.q.size == Elastic::Capacity);
    q.q.flush();
    assert(q.q.write(both, 48) && q.q.read(both, 48));
    for (auto sample : both)
        assert(!sample);
}
