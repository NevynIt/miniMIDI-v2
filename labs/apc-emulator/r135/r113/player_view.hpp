#pragma once
#include "oled.hpp"
#include <atomic>

namespace r113 {
// Optional R105 adapter. Only the producer inspects the renderer-owned song.
// Keep the crossing to one coherent 32-bit value, even on a scene change.
struct PlayerView {
    static_assert(std::atomic<uint32_t>::is_always_lock_free);
    std::atomic<uint32_t> word{0};
    unsigned meter = 0, steps = 0;
    bool panic = false;

    // One call per rendered 48-frame block, after Music::render updated the
    // slot and stopped arrays. m.scene is an invalidation counter, not a row.
    template <class Player, class Answer>
    void publish(Player &player, Answer &answer, unsigned peak, Bank bank) {
        auto &m = player.p.m;
        // A 15-segment, linear, post-master mono peak. Decay one step / 32 ms.
        if (!(steps & 31) && meter)
            --meter;
        unsigned level = (peak * 15u + 32766u) / 32767u;
        if (level > meter)
            meter = level;
        if (m.panic)
            meter = 0;
        if ((steps++ & 15) && m.panic == panic)
            return;
        panic = m.panic;
        auto t = m.seq.transport();
        unsigned scene = 0;
        for (unsigned tr = 0; tr < 8; ++tr)
            if (!m.song.stopped[tr]) {
                unsigned row = unsigned(m.song.slot[tr]) + 1;
                if (scene && row != scene) {
                    scene = 6;
                    break;
                }
                scene = row;
            }
        Mode mode = panic ? Mode::Panic : player.showing ? Mode::Show : t.playing ? Mode::Play : Mode::Stop;
        Delta d = Delta::Off;
        if (answer.enabled.load(std::memory_order_relaxed)) {
            if (!t.playing || panic)
                d = Delta::Idle;
            else if (t.milliBpm != 120000)
                d = Delta::Tempo;
            else if (answer.bound.load(std::memory_order_relaxed))
                d = Delta::Link;
            else if (answer.waiting || !answer.faults.load(std::memory_order_relaxed))
                d = Delta::Wait;
            else
                d = Delta::Lost;
        }
        unsigned bpm = unsigned(t.milliBpm + 500) / 1000;
        word.store(uint32_t(mode) | (uint32_t(bank) << 2) | (uint32_t(d) << 4) | ((scene & 7) << 7) |
                       ((bpm & 511) << 10) | ((m.song.master & 127u) << 19) | ((meter & 15) << 26),
                   std::memory_order_release);
    }
    // Read panel sessions on the foreground owner. A native PC connection
    // never counts as real hardware. A simulation is explicitly marked.
    View read(bool real, bool sim) const {
        auto w = word.load(std::memory_order_acquire);
        return {Mode(w & 3),         Bank((w >> 2) & 3), real ? Panel::Live : sim ? Panel::Sim : Panel::Off,
                Delta((w >> 4) & 7), (w >> 7) & 7,       (w >> 10) & 511,
                (w >> 19) & 127,     (w >> 26) & 15};
    }
};
} // namespace r113
