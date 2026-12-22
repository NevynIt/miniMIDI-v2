#pragma once
#include "music.hpp"
#include "embedded.hpp"
#include "long_bank.hpp"
#include "gaps.hpp"
#include <new>
namespace r128 {
constexpr unsigned Rate = 48000, Block = 48, Bar = 2 * Rate, Hold = 2 * Bar, Full = 240000;
struct Event {
    unsigned frame;
    uint8_t strip, key, velocity;
};
constexpr Event liveScore[] = {
#include "phrase.inc"
};
// Strengths from R125's first four played notes. R99 Reed pitches and velocities.
constexpr uint8_t dynamics[] = {32, 64, 96, 127};
struct Scene {
    live::Music m;
    mmb1::Bank flash{}, stage{};
    unsigned index = 0, clock = 0;
    bool open(bool full, bool concert = false) {
        new (&m) live::Music{};
        m.init();
        if (mmb1::decode(mmb1::embedded, sizeof mmb1::embedded, flash) != mmb1::Error::ok ||
            mmb1::decode(mmb1::longBank, sizeof mmb1::longBank, stage) != mmb1::Error::ok)
            return false;
        m.attacks.bind(full ? &stage : nullptr, &flash);
        m.song.tempo = 120;
        m.seq.tempo(120000);
        m.song.strip[2].tone = 86;
        m.song.strip[2].x = m.song.strip[5].y = concert ? 74 : 0;
        m.song.audio.wet[4] |= 1u << 5;
        m.richReed = true;
        clock = index = 0;
        return true;
    }
    void note(unsigned t, unsigned key, unsigned vel, unsigned offset = 0) {
        m.enqueue(live::Music::direct + t,
                  {uint8_t(offset), uint8_t(vel ? 144 : 128), uint8_t(key), uint8_t(vel)});
    }
    void chord(bool down, unsigned offset = 0) {
        note(2, 62, down ? 85 : 0, offset);
        note(2, 65, down ? 72 : 0, offset);
        note(2, 69, down ? 77 : 0, offset);
    }
    void hit(unsigned cell, unsigned offset = 0) {
        auto vel = dynamics[(cell / 2) % 4];
        note(0, cell % 2 ? 38 : 36, vel, offset);
    }
    void play(int16_t *out, unsigned n, bool concert, bool kit = true) {
        if (concert) {
            while (index < sizeof(liveScore) / sizeof(*liveScore) && liveScore[index].frame < clock + n) {
                auto e = liveScore[index++];
                note(e.strip, e.key, e.velocity, e.frame - clock);
            }
        } else {
            if (!clock)
                chord(true, 28);
            if (clock <= 180000 && clock + n > 180000)
                chord(false, 180000 - clock);
            if (kit)
                while (index * 12000 < clock + n) {
                    hit(index, index * 12000 - clock);
                    ++index;
                }
        }
        m.render(out, n);
        clock += n;
    }
};
// Simulated Delta computes two controls, using R126's real, consecutive
// stereo energy bins. A partial or flat bar leaves local control untouched.
struct Peer {
    gaps::Meter meter{1, 0};
    unsigned block = 0;
    Depth result{};
    bool complete = false;
    void push(const int16_t *stereo) {
        // The R126 meter quantizes energy after a 29-bit shift. Scale an
        // isolated quiet kit for analysis only, never the audible master.
        int16_t input[96];
        for (unsigned i = 0; i < 96; i++)
            input[i] = live::Music::pcm(8 * int(stereo[i]));
        meter.push(1, block++, input);
        if (meter.complete()) {
            complete = gaps::dynamic(meter.e);
            if (complete)
                result = summary(meter.e.bin);
            meter = gaps::Meter{1, block};
        }
    }
};
} // namespace r128
