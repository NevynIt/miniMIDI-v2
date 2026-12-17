#pragma once
#include "dsp/rack.hpp"
#include "keys.hpp"

namespace mm {
// The DSP-VM Keys patch, specialized for Fixed16 at 48 kHz. See tests/studio.cpp
// for the original interpreter running alongside this implementation.
class Keys {
    using Sample = dsp::Sample;
    struct Oscillator {
        dsp::Phase phase = 0, octave = 0, step = 0;
        Sample level = 0, gate = 0, start = 0;
        unsigned residual = 0, stage = 0, age = 0;
    } osc[keys::voices];
    dsp::Instrument instrument;
    uint64_t clock = 0;
    unsigned rise = keys::rise, tail = keys::tail, loss = keys::loss;
    Sample colour = keys::colour;

    void hook(int i, dsp::Hook h) {
        auto& a = osc[i];
        if (h == dsp::Hook::Attack) {
            const auto& voice = instrument.voices[i];
            a.step = keys::step[voice.key];
            a.level = keys::velocity[voice.velocity];
            a.residual = 0;
            a.stage = 0;
        } else if (h == dsp::Hook::Stop) {
            a.level = 0;
            a.stage = 0;
        }
    }

    // Fixed16 ADSR from VM::step. |end-start| * age fits in unsigned 32 bits
    // for the patch's longest segment of 96,000 samples.
    bool envelope(Oscillator& a, bool key) const {
        if ((key && (a.stage == 0 || a.stage == 4)) || (!key && a.stage && a.stage != 4)) {
            a.stage = key ? 1 : 4;
            a.age = 0;
            a.start = a.gate;
        }
        if (!a.stage) {
            a.gate = 0;
            return false;
        }
        if (a.stage == 3) {
            a.gate = keys::hold;
            return true;
        }
        unsigned duration = a.stage == 1 ? rise : a.stage == 2 ? keys::fall : tail;
        Sample end = a.stage == 1 ? 32767 : a.stage == 2 ? keys::hold : 0;
        if (++a.age >= duration) {
            a.start = a.gate = end;
            a.age = 0;
            a.stage = a.stage == 4 ? 0 : a.stage + 1;
        } else {
            int delta = end - a.start;
            int change = unsigned(std::abs(delta)) * a.age / duration;
            a.gate = a.start + (delta < 0 ? -change : change);
        }
        return a.stage != 0;
    }

  public:
    // Reserve the same bounded storage as Rack::parse once before launching core 1.
    Keys() {
        instrument.voices.resize(keys::voices);
        instrument.held.reserve(128);
        instrument.pedals.reserve(32);
    }
    void reset() {
        instrument.held.clear();
        instrument.pedals.clear();
        std::fill(instrument.voices.begin(), instrument.voices.end(), dsp::Voice{});
        std::fill_n(osc, keys::voices, Oscillator{});
        rise = keys::rise;
        tail = keys::tail;
        loss = keys::loss;
        colour = keys::colour;
        clock = 0;
    }
    unsigned active() const {
        unsigned n = 0;
        for (const auto& voice : instrument.voices)
            n += voice.mode != dsp::Voice::Idle;
        return n;
    }
    void midi(uint8_t status, uint8_t a, uint8_t b, uint8_t port = 1) {
        using E = dsp::Event;
        if (a > 127 || b > 127)
            return;
        int type;
        switch (status & 0xf0) {
        case 0x80:
            type = E::Off;
            break;
        case 0x90:
            type = E::On;
            break;
        case 0xb0:
            switch (a) {
            case 71:
                loss = keys::cc71[b];
                return;
            case 72:
                tail = keys::cc72[b];
                return;
            case 73:
                rise = keys::cc73[b];
                return;
            case 74:
                colour = keys::cc74[b];
                return;
            case 64:
            case 120:
            case 123:
                type = E::CC;
                break;
            default:
                return;
            }
            break;
        default:
            return;
        }
        dsp::allocate(instrument, clock, {0, type, port, 1 + (status & 15), a, b},
                      [&](int i, dsp::Hook h) { hook(i, h); });
    }
    void render(Sample (&out)[64]) {
        using namespace dsp;
        constexpr unsigned count = 64;
        int32_t mix[64]{};
        for (unsigned i = 0; i < keys::voices; ++i) {
            auto& voice = instrument.voices[i];
            if (voice.mode == Voice::Idle)
                continue;
            auto& a = osc[i];
            for (unsigned j = 0; j < count; ++j) {
                if (!envelope(a, voice.mode != Voice::Tail)) {
                    voice.mode = Voice::Idle;
                    break;
                }
                Sample x = sine(a.phase), y = sine(a.octave);
                a.phase = advance(a.phase, a.step);
                a.octave = advance(a.octave, a.step * 2u);
                x = add(scale(x, keys::fundamental), scale(y, colour));
                mix[j] += scale(scale(scale(x, a.gate), a.level), keys::gain);
                // VM decay with the discarded fractional bits fed back.
                unsigned product = unsigned(a.level) * loss + a.residual;
                a.residual = product & 0xffffffu;
                a.level -= product >> 24;
            }
        }
        for (unsigned j = 0; j < count; ++j)
            out[j] = saturate(mix[j]);
    }
};

class Effects {
    using Sample = dsp::Sample;
    // The delay lines are read only after one full trip. Resetting the write
    // count clears their history without a long memset on the audio thread.
    template <unsigned N> struct Delay {
        Sample data[N]{};
        unsigned cursor = 0, filled = 0;
        Sample read() const { return filled == N ? data[cursor] : 0; }
        void write(Sample v) {
            data[cursor] = v;
            if (++cursor == N)
                cursor = 0;
            if (filled < N)
                ++filled;
        }
        void reset() { cursor = filled = 0; }
    };
    template <unsigned N> struct Comb {
        Delay<N> line;
        int damping = 0;
        int tick(int x) {
            int y = line.read();
            damping = (3 * y + damping) / 4;
            line.write(dsp::saturate(x + damping * 3 / 4));
            return y;
        }
        void reset() {
            line.reset();
            damping = 0;
        }
    };
    template <unsigned N> struct Diffuser {
        Delay<N> line;
        int tick(int x) {
            int y = line.read() - x / 2;
            line.write(dsp::saturate(x + y / 2));
            return y;
        }
    };
    Comb<1301> a;
    Comb<1559> b;
    Comb<1747> c;
    Comb<1999> d;
    Diffuser<337> e;
    Diffuser<149> f;
    dsp::Phase phase = 0;
    const dsp::Native* ring = dsp::native(3);

  public:
    void reset() {
        phase = 0;
        a.reset();
        b.reset();
        c.reset();
        d.reset();
        e.line.reset();
        f.line.reset();
    }
    Sample process(Sample x, bool robot, bool reverb) {
        if (robot) {
            x = ring->run(x, dsp::sine(phase));
            phase = dsp::advance(phase, keys::carrier);
        }
        if (!reverb)
            return x;
        // Mono Schroeder network, four damped combs followed by two allpasses.
        int feed = x / 4;
        int sum = a.tick(feed) + b.tick(feed) + c.tick(feed) + d.tick(feed);
        int wet = f.tick(e.tick(sum / 4));
        return dsp::saturate(3 * x / 4 + wet);
    }
};
} // namespace mm
