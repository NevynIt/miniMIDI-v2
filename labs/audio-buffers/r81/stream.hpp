#pragma once
#include "grouped.hpp"
#include <cstddef>

// Finite DMA rings. Authorisation still expires at the end of one burst.
// Precompute the repeating payload, then refresh both the expected RX
// number and each TX number for every frame. No external memory access.
namespace continuous {
using namespace d0;
constexpr unsigned Ring = 128, Period = 16;
struct alignas(16384) Buffer {
    uint32_t rx[Ring][32];
    uint32_t tx[Ring][16];
};
static_assert(sizeof(Buffer) == 32768 && offsetof(Buffer, tx) == 16384);
inline Buffer buf;
struct Expected {
    uint32_t mask[32], value[32];
};
inline Expected ref[Period];
inline uint32_t scatter[256];
inline uint16_t code[256];
struct Progress {
    unsigned frames, checked, first, last, backlog, beginUs, elapsed, errors, badFrame, badWord, badMask, got,
        want, f0, f1;
};
inline Progress log;
inline bool active(const Setup &s) {
    return s.phase == Play && s.id >= 900;
}
inline unsigned length(unsigned id) {
    return id < 1000 ? 12000 : 576000;
}
inline bool compact([[maybe_unused]] unsigned id) {
#ifdef DENSE_PCM
    return id % 10 >= 7;
#else
    return false;
#endif
}
inline uint32_t number(unsigned id, unsigned f) {
#ifdef DENSE_PCM
    if (compact(id))
        return (0xb000u + (id - 900) * 257 + f + 5) & 0xffffu;
#endif
    return 0xc0000000u | ((id - 900) << 20) | (5 + f);
}
inline void refresh(const Setup &s, unsigned f) {
    auto t = number(s.id, f);
    auto *w = buf.tx[f % Ring];
#ifdef DENSE_PCM
    if (compact(s.id) && s.board == A) {
        // One pair word contains the 16-bit number and its enables.
        w[0] = (uint32_t(code[t >> 8]) << 16) | code[t & 255];
        return;
    }
#endif
    if (s.board == A) {
        w[0] = (uint32_t(code[t >> 24]) << 16) | code[(t >> 16) & 255];
        w[1] = (uint32_t(code[(t >> 8) & 255]) << 16) | code[t & 255];
    } else
        w[0] = t;
}
inline void prepare(const Setup &s, const Lease &l) {
    log = {};
    log.frames = length(s.id);
    for (unsigned b = 0; b < 256; ++b) {
        uint32_t bits = 0, pairs = 0;
        for (int i = 7; i >= 0; --i) {
            unsigned v = (b >> i) & 1u;
            bits = (bits << 4) | v;
            pairs = (pairs << 2) | (1u | (v << 1));
        }
        code[b] = pairs;
        scatter[b] = bits;
    }
    for (unsigned f = 0; f < Period; ++f) {
        auto &r = ref[f];
        r = {};
        auto *w = buf.tx[f];
        for (unsigned j = 0; j < 16; ++j)
            w[j] = 0;
        if (s.board != A)
            w[2] = 207;
        grouped::payload(s, l, 8 + f, [&](unsigned b, unsigned start, unsigned n, unsigned value) {
            unsigned lane = s.separate ? b : 0;
            for (unsigned j = 0; j < n; ++j) {
                unsigned i = start + j, v = (value >> (n - 1 - j)) & 1u, shift = 28 - 4 * (i % 8) + lane;
                r.mask[i / 8] |= 1u << shift;
                r.value[i / 8] |= v << shift;
                if (b == s.board)
                    w[i / 16] |= (1u | (v << 1)) << (30 - 2 * (i % 16));
            }
        });
    }
    for (unsigned f = 0; f < Ring; ++f) {
        if (f >= Period)
            for (unsigned j = 0; j < 16; ++j)
                buf.tx[f][j] = buf.tx[f % Period][j];
        refresh(s, f);
    }
}
inline void service(const Setup &s, unsigned completed, unsigned now, uint32_t *head) {
    if (completed <= log.checked || log.errors)
        return;
    if (!log.checked)
        log.beginUs = now;
    unsigned behind = completed - log.checked;
    if (behind > log.backlog)
        log.backlog = behind;
    if (behind >= Ring - 4) {
        log.errors = 2;
        return;
    }
    for (unsigned f = log.checked; f < completed; ++f) {
        auto &r = ref[f % Period];
        auto *wire = buf.rx[f % Ring];
        auto n = number(s.id, f);
#ifdef DENSE_PCM
        if (compact(s.id)) {
            r.mask[0] = r.mask[1] = 0x11111111;
            r.value[0] = scatter[n >> 8];
            r.value[1] = scatter[n & 255];
        } else
#endif
            for (unsigned j = 0; j < 4; ++j) {
                r.mask[j] = 0x11111111;
                r.value[j] = scatter[(n >> (24 - j * 8)) & 255];
            }
        for (unsigned j = 0; j < 32; ++j) {
            const auto v = wire[j];
            if (f < Frames)
                head[32 * f + j] = v;
            if (((v ^ r.value[j]) & r.mask[j]) != 0) {
                log.errors = 1;
                log.badFrame = f;
                log.badWord = j;
                log.badMask = r.mask[j];
                log.got = v;
                log.want = r.value[j];
                return;
            }
        }
        if (!f)
            log.first = n;
        log.last = n;
        if (f + Ring < log.frames)
            refresh(s, f + Ring);
        log.checked = f + 1;
    }
    if (completed == log.frames)
        log.elapsed = now - log.beginUs;
}
} // namespace continuous
