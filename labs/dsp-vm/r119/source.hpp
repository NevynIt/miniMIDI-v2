// Diagnostic source only. The integration already has its own live::Music.
#pragma once
#include "music.hpp"
#include "flash.hpp"
#include "workers.hpp"
namespace r119 {
struct Note {
    uint32_t frame;
    uint8_t strip, key, velocity;
};
// Exact R99 D minor events from 81454abfb2fb. Keep the pickups at 28 and 47.
constexpr Note score[] = {
#include "phrase.inc"
};
constexpr unsigned startBlock = 100, blocks = 5000;
constexpr unsigned endBlock = startBlock + blocks + Hop;

class Source {
    live::Music m;
    mmb1::Bank flash{};
    unsigned cursor = 0;
    bool initialized = false;

  public:
    unsigned drops = 0, hits = 0, limited = 0;
    void begin() {
        if (!initialized) {
            m.init();
            initialized = mmb1::decode(mmb1::embedded, sizeof mmb1::embedded, flash) == mmb1::Error::ok;
            m.attacks.bind(nullptr, initialized ? &flash : nullptr);
            // Unity tap below the limiter threshold, no local X/Y echoes.
            m.song.master = 48;
            m.song.audio.wet[3] = m.song.audio.wet[4] = 0;
            m.song.strip[2].tone = 86;
            m.song.strip[2].pan = 46;
            m.song.strip[5].pan = 99;
        }
        m.quiet();
        m.frames = m.drops = m.attacks.hits[1] = 0;
        cursor = drops = hits = limited = 0;
    }
    void render(uint32_t k, Stereo &dry, r120::Batch &notes) {
        dry = {};
        notes = {};
        if (!initialized || k < startBlock || k >= startBlock + blocks)
            return;
        const uint32_t at = (k - startBlock) * Frames;
        while (cursor < sizeof(score) / sizeof(Note) && score[cursor].frame < at + Frames) {
            const Note e = score[cursor++];
            if (e.frame < at) {
                ++drops;
                continue;
            }
            const auto offset = uint8_t(e.frame - at), status = uint8_t(e.velocity ? 0x90 : 0x80);
            m.enqueue(live::Music::direct + e.strip, {offset, status, e.key, e.velocity});
            if (e.strip == 2 && !notes.append({offset, 2, 1, 3, status, e.key, e.velocity}))
                ++drops;
        }
        m.render(dry.pcm, Frames);
        for (auto x : dry.pcm)
            limited += x >= 21000 || x <= -21000;
        hits = m.attacks.hits[1];
        drops += m.drops;
        m.drops = 0;
    }
};
} // namespace r119
