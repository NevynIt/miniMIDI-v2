// MIT · miniMIDI R99. Single audio owner. Include the R98 mmb1.hpp alongside this file.
#pragma once
#include "mmb1.hpp"

namespace r99 {
enum class Source : uint8_t { synth, flash, sd };
struct Owner {
    uint8_t source;
    uint32_t session;
};

class Player {
  public:
    static constexpr unsigned capacity = 4;
    static constexpr uint8_t oneShot = 255;

    // Banks and their backing bytes must stay immutable while referenced.
    // Rebinding changes new attacks only. Panic before recycling the old arena.
    void bind(const mmb1::Bank *sd, const mmb1::Bank *flash = nullptr) {
        card_ = sd;
        rom_ = flash;
    }
    Source source(unsigned id) const {
        if (card_ && card_->find(id))
            return Source::sd;
        return rom_ && rom_->find(id) ? Source::flash : Source::synth;
    }

    // Use Live's allocated melodic slot as the handle. Drums are independent
    // one-shots. The caller cancels an old slot on reuse, including synth-only reuse.
    bool strike(Owner owner, unsigned strip, unsigned id, unsigned key, unsigned velocity,
                unsigned tuning = 0, uint8_t slot = oneShot) {
        if (strip >= 8 || id >= mmb1::slots || key > 127 || !velocity || velocity > 127 || tuning >= 8)
            return false;
        const auto *s = card_ ? card_->find(id) : nullptr;
        const Source bank = s ? Source::sd : Source::flash;
        if (!s && rom_)
            s = rom_->find(id);
        if (!s)
            return false;
        cancel(slot);
        auto &v = choose(id < mmb1::reed);
        if (v.sample)
            ++steals;
        // Q16 source position. A 64 KiB image has fewer than 32768 frames.
        const uint32_t step =
            id < mmb1::reed ? uint32_t(mmb1::tuning_q7[tuning]) * 256 : pitch(int(key) - int(s->root));
        v = {s,
             0,
             step,
             ++serial_,
             owner.session,
             owner.source,
             uint8_t(strip),
             uint8_t(id),
             uint8_t(velocity),
             slot,
             0,
             bank};
        ++hits[unsigned(bank)];
        return true;
    }

    // Once per output frame AFTER its events. Unity is useful for independent
    // PCM checks. Live uses mix<2> for 12 dB headroom before the strip inserts.
    template <unsigned shift = 0> void mix(int (&dry)[8]) {
        static_assert(shift <= 15);
        for (auto &v : voices_) {
            if (!v.sample)
                continue;
            const auto &s = *v.sample;
            const unsigned i = v.pos >> 16;
            // Keep the whole signed weighted sum before truncation toward zero.
            // Q15 weights fit in int32 even for opposite full-scale endpoints.
            const int f = int((v.pos >> 1) & 32767);
            const int a = s.at(i);
            const int pcm = f ? (a * (32768 - f) + s.at(i + 1) * f) / 32768 : a;
            int x = pcm * v.velocity / 127;
            if (v.fade) {
                x = x * v.fade / 64;
                if (!--v.fade)
                    v.sample = nullptr;
            }
            dry[v.strip] += x / (1 << shift);
            v.pos += v.step;
            if ((v.pos >> 16) >= s.frames)
                v.sample = nullptr;
        }
    }

    // Release only when the parent releases (including pedal-up), never on
    // bare key-up under sustain. A stolen parent cannot keep its old attack.
    void release(uint8_t slot) {
        if (slot != oneShot)
            for (auto &v : voices_)
                if (v.sample && v.slot == slot && !v.fade)
                    v.fade = 64;
    }
    void cancel(uint8_t slot) {
        if (slot != oneShot)
            for (auto &v : voices_)
                if (v.slot == slot)
                    v.sample = nullptr;
    }
    void detach(Owner owner) {
        for (auto &v : voices_)
            if (v.source == owner.source && v.session == owner.session)
                v.sample = nullptr;
    }
    void panic() {
        for (auto &v : voices_)
            v = {};
    }

    // Inspection and cumulative counters, retained through panic.
    struct Voice {
        const mmb1::Sample *sample;
        uint32_t pos, step, started, session;
        uint8_t source, strip, id, velocity, slot, fade;
        Source bank;
    };
    const Voice &voice(unsigned i) const { return voices_[i]; }
    unsigned active() const {
        unsigned n = 0;
        for (auto &v : voices_)
            n += v.sample != nullptr;
        return n;
    }
    uint32_t hits[3]{}, steals{};

  private:
    const mmb1::Bank *card_{}, *rom_{};
    uint32_t serial_{};
    Voice voices_[capacity]{};

    static uint32_t pitch(int semitones) {
        // round(2^(n/12) * 32768), at 24 kHz into 48 kHz.
        constexpr uint16_t steps[] = {32768, 34716, 36781, 38968, 41285, 43740,
                                      46341, 49097, 52016, 55109, 58386, 61858};
        const unsigned n = unsigned(semitones + 132);
        const uint32_t base = steps[n % 12];
        const unsigned oct = n / 12;
        return oct >= 11 ? base << (oct - 11) : (base + (1u << (10 - oct))) >> (11 - oct);
    }
    Voice &choose(bool drum) {
        // Release tails first. A busy drum pattern steals other hits before
        // cutting breath from a held key. Within each class take the oldest.
        auto priority = [drum](const Voice &v) { return v.fade ? 2 : int(drum && v.id < mmb1::reed); };
        auto *pick = &voices_[0];
        for (auto &v : voices_) {
            if (!v.sample)
                return v;
            if (priority(v) > priority(*pick) ||
                (priority(v) == priority(*pick) && serial_ - v.started > serial_ - pick->started))
                pick = &v;
        }
        return *pick;
    }
};

// Low-cost two-operator Reed. Parabolic sine approximation, phase in turns
// modulo 2^32, output in the Live oscillator's +/-128 range. No second ADSR.
inline int reed(uint32_t phase, int velocity, int tone) {
    auto sine = [](uint32_t p) {
        const int x = int((p >> 16) & 32767);
        const int y = (x * (32768 - x)) >> 21;
        return (p >> 31) ? -y : y;
    };
    const int depth = (velocity + 32) * (tone + 12);
    const int warp = sine(phase * 2u) * depth;
    return sine(phase + uint32_t(warp) * 256u);
}
} // namespace r99
