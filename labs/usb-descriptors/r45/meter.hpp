#pragma once
#include <cstdint>
namespace r45 {
struct Packet {
    uint8_t cin, status, key, value;
    bool attack() const { return cin == 9 && value; }
    bool keyEvent() const {
        return (cin == 8 || cin == 9) && (status >> 4) == cin && key < 128 && value < 128;
    }
};
static_assert(sizeof(Packet) == 4);
constexpr uint32_t none = 0xffffffff;
enum Reason : uint32_t {
    NoSilence = 1,
    Overlap = 2,
    Gap = 4,
    Missing = 8,
    Duplicate = 16,
    Orphan = 32,
    Unsent = 64
};
struct Event {
    uint32_t rx, submit, ack, onset = none, packet = none, frame = none, gaps, flags, phase, quiet,
                              mate = none;
    Packet msg;
};
struct Counts {
    uint32_t sofs, missed, duplicates, shorts, wide, pcm, frames, active, nonzero, ledTx, ledMessages,
        largestGap;
    uint32_t gaps() const { return missed + shorts; }
};
struct Meter {
    static constexpr unsigned limit = 256;
    Counts phase[2]{};
    Event ev[limit]{};
    unsigned used{}, held{}, pairs{}, orphan{}, duplicates{}, pending = none, quiet{}, prev = none, lastPCM{},
                                                              gaps{};
    int index(unsigned status, unsigned key) const {
        for (int i = int(used) - 1; i >= 0; i--) {
            const auto& e = ev[i];
            if (e.msg.attack() && e.mate == none && e.msg.key == key && (e.msg.status & 15) == (status & 15))
                return i;
        }
        return -1;
    }
    void sof(unsigned mode, unsigned n) {
        auto& s = phase[mode];
        ++s.sofs;
        if (prev != none) {
            const unsigned delta = (n - prev) & 2047;
            if (!delta)
                ++s.duplicates;
            if (delta > 1) {
                gaps += delta - 1;
                s.missed += delta - 1;
                quiet = 0;
            }
        }
        prev = n;
    }
    bool key(unsigned mode, Packet m, uint32_t rx, uint32_t submit, uint32_t ack, bool sent) {
        if (!m.keyEvent() || used == limit)
            return false;
        int other = index(m.status, m.key);
        auto& e = ev[used];
        e.msg = m;
        e.phase = mode;
        e.rx = rx;
        e.submit = submit;
        e.ack = ack;
        e.gaps = gaps;
        e.quiet = quiet;
        if (!sent)
            e.flags |= Unsent;
        if (m.attack()) {
            if (other >= 0) {
                ++duplicates;
                e.flags |= Duplicate;
            }
            if (quiet < 8)
                e.flags |= NoSilence;
            if (held)
                e.flags |= Overlap;
            if (pending != none) {
                ev[pending].flags |= Overlap | Missing;
                e.flags |= Overlap;
            }
            ++held;
            pending = used;
        } else if (other >= 0) {
            ev[other].mate = used;
            e.mate = unsigned(other);
            --held;
            ++pairs;
        } else {
            e.flags |= Orphan;
            ++orphan;
        }
        ++used;
        return true;
    }
    void pcm(unsigned mode, const uint8_t* src, int bytes, uint32_t done) {
        auto& s = phase[mode];
        if (lastPCM && done - lastPCM > s.largestGap)
            s.largestGap = done - lastPCM;
        lastPCM = done;
        if (bytes < 188 || bytes > 196 || bytes % 4) {
            ++s.shorts;
            ++gaps;
            quiet = 0;
            return;
        }
        if (bytes != 192)
            ++s.wide;
        ++s.pcm;
        const unsigned n = unsigned(bytes) / 4;
        s.frames += n;
        unsigned first = n;
        for (unsigned j = 0; j < n; ++j) {
            const auto* p = src + j * 4;
            if (p[0] | p[1] | p[2] | p[3]) {
                if (first == n)
                    first = j;
                ++s.nonzero;
            }
        }
        if (first < n) {
            quiet = 0;
            ++s.active;
        } else
            ++quiet;
        if (pending != none) {
            auto& e = ev[pending];
            if (gaps != e.gaps)
                e.flags |= Gap;
            if (done - e.rx > 40000) {
                e.flags |= Missing;
                pending = none;
            } else if (first < n) {
                e.packet = s.sofs - 1;
                e.frame = first;
                e.onset = done;
                pending = none;
            }
        }
    }
    void finish() {
        if (pending != none)
            ev[pending].flags |= Missing;
    }
};
} // namespace r45
