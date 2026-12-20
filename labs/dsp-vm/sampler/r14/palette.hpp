#pragma once
#include "instrument.hpp"

// Shared by the IRQ bench and the event-clock model. No MIDI information enters
// prepare().
namespace palette {
using namespace samples;
struct Starts {
    unsigned attacks = 0, compact = 0, bytes = 0, us = 0;
};

// One attack per distinct source range and encoding. Keep a complete small loop
// in the attack arena. Other loops enter the rolling cache through
// Player::request.
template <class Read>
bool prepare(Instrument &p, unsigned rolling, bool share, Read read, Starts &s) {
    auto &c = p.cache;
    auto &idx = p.index;
    const unsigned n = idx.head->zones;
    if (rolling >= c.count || rolling < 2 || n > Cache::MaxStarts || c.firstZone || c.pending)
        return false;
    s = {};
    uint8_t owner[Cache::MaxStarts];
    unsigned rate = 0, fixed = 0;
    for (unsigned i = 0; i < n; ++i) {
        auto &z = idx.zones[i];
        owner[i] = i;
        if (share)
            for (unsigned j = 0; j < i; ++j) {
                auto &a = idx.zones[j];
                if (a.file == z.file && a.offset == z.offset && a.frames == z.frames &&
                    a.rate == z.rate && a.bits == z.bits && a.channels == z.channels &&
                    bool(a.loop) == bool(z.loop)) {
                    owner[i] = j;
                    break;
                }
            }
        if (owner[i] != i)
            continue;
        ++s.attacks;
        if (z.loop && z.frames <= 2 * PageBytes / z.stride()) {
            fixed += z.frames * z.stride();
            ++s.compact;
        } else
            rate += z.rate * z.stride();
    }
    const unsigned budget = (c.count - rolling) * PageBytes;
    if (fixed > budget)
        return false;
    s.us = rate ? uint64_t(budget - fixed) * 1000000 / rate : 0;
    for (unsigned i = 0; i < n; ++i) {
        auto &z = idx.zones[i];
        auto &start = c.starts[i];
        if (owner[i] != i) {
            start = c.starts[owner[i]];
            start.region = &z;
            continue;
        }
        unsigned frames = z.frames;
        if (!z.loop || z.frames > 2 * PageBytes / z.stride())
            frames = std::min(frames, unsigned(uint64_t(budget - fixed) * z.rate / rate));
        unsigned len = frames * z.stride();
        if (!len || len > budget - s.bytes)
            return false;
        start = {&z, 0, frames, 0, true, c.pcm + rolling * PageBytes + s.bytes};
        for (unsigned j = 0; j < len; j += PageBytes)
            if (!read(Request{z.file, z.offset + j, std::min(len - j, PageBytes)}, start.data + j))
                return false;
        s.bytes += len;
    }
    c.count = rolling;
    c.firstZone = idx.zones;
    c.startCount = n;
    return true;
}

inline void reset(Instrument &p, unsigned pages, bool wet = true) {
    p.silence();
    p.cache.clear(pages);
    p.stats = {};
    p.seed = 72343;
    p.serial = 0;
    p.limit = 16;
    p.headroom = 2;
    p.lookahead = 5;
    p.streamKBps = 0; // only the explicit capped-kit comparison retires early
    p.wet = wet;
    for (auto &fx : p.fx)
        fx = studio::FxImage::ember();
}

enum Piece { Drums, Organ, Layers, Stereo, Loose, Change, Octave, Overlap, CappedKit, Pieces };
inline unsigned program(Piece piece) {
    constexpr unsigned programs[] = {6, 7, 8, 9, 10, 8, 9, 9, 6};
    return programs[piece];
}
// The test driver delivers only current events. Frame 0 is the first received
// note.
inline void event(Instrument &p, Piece piece, unsigned keys, unsigned block) {
    if (!block)
        p.midi(192, program(piece), 0);
    auto note = [&](unsigned k, unsigned v) { p.midi(144, k, v); };
    auto off = [&](unsigned k) { p.midi(128, k, 0); };
    if (piece == Drums || piece == CappedKit) {
        if (piece == CappedKit)
            p.limit = 6;
        constexpr uint8_t hits[] = {36, 42, 38, 42, 36, 36, 38, 46};
        constexpr uint8_t velocity[] = {112, 65, 58, 87, 72, 48, 119, 108};
        if (block % 125 == 0) {
            auto i = block / 125 % 8;
            if (block)
                off(hits[(i + 7) % 8]);
            note(hits[i], velocity[i]);
        }
    } else if (piece == Change) {
        switch (block) {
        case 0:
            note(60, 33);
            break;
        case 115:
            off(60);
            break;
        case 140:
            note(60, 34);
            break;
        case 208:
            p.midi(176, 64, 127);
            off(60);
            break;
        case 300:
            note(60, 107);
            break;
        case 390:
            p.midi(176, 64, 0);
            off(60);
            break;
        case 630:
            p.midi(192, 7, 0);
            note(64, 85);
            break;
        case 749:
            p.midi(192, 9, 0);
            off(64);
            note(65, 110);
            break;
        case 895:
            p.midi(176, 74, 20);
            off(65);
            break;
        case 1125:
            p.midi(192, 10, 0);
            note(75, 89);
            break;
        case 1335:
            off(75);
            break;
        case 1575:
            note(75, 97);
            break;
        case 1750:
            off(75);
            break;
        }
    } else if (piece == Organ) {
        if (!block)
            note(60, 98);
    } else {
        constexpr uint8_t chord[] = {60, 64, 67, 72, 55, 48, 76, 80};
        constexpr uint8_t waves[] = {75, 79, 82, 87, 71, 77, 81, 84};
        if (!block || (piece == Overlap && block == 256)) {
            for (unsigned j = 0; j < keys; ++j) {
                auto k = piece == Loose ? waves[j] : chord[j];
                // Deliberately transpose a whole octave without changing zones.
                if (piece == Octave) {
                    note(k, 100);
                    for (auto &v : p.voices)
                        if (v.z && v.id == p.serial)
                            v.step *= 2;
                } else
                    note(k, 100);
            }
        }
    }
}
} // namespace palette
