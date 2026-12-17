#pragma once
#include "audio.hpp"
#include "../src/audio.hpp"
#include "engine.hpp"
#include "../engine/duet/duet.hpp"
namespace player {
using namespace bridge;
using Frame = engine::Frame;
inline mm::Ring<Frame, 512> output, input;
inline mm::Ring<engine::Midi, 128> events;
inline uint32_t generation, ready, fault;
inline unsigned micLevel = 0;
inline void stop() {
    micLevel = 0;
    mm::Ring<Frame>::publish(generation, generation + 1);
}
inline void send(Packet p, Byte part = 0) {
    if ((p.status & 240) == 176 && p.a == 91) {
        micLevel = p.b;
        return;
    }
    // Channel 2 plays Reed. Other channels play Prism.
    engine::Midi event{Byte(part ? part : ((p.status & 15) == 1 ? 2 : 1)), Byte(p.header & 15), p.status, p.a,
                       p.b};
    if (!events.push(&event, 1))
        stop();
}
inline bool render() {
    Frame dry[64]{}, out[64]{};
    engine::Midi midi[engine::maxEvents];
    unsigned count = std::min<unsigned>(engine::maxEvents, events.size());
    events.pop(midi, count);
    if (input.size() > 256)
        input.discard();
    input.pop(dry, 64);
    if (!engine::process(dry, out, {midi, count}))
        return false;
    return output.push(out, 64);
}
inline void run() {
    if (!engine::init()) {
        mm::Ring<Frame>::publish(fault, 1);
        return;
    }
    engine::reset();
    duet::fx(2, 56);
    uint32_t seen = 0;
    while (true) {
        auto requested = mm::Ring<Frame>::read(generation);
        if (requested != seen) {
            events.discard();
            input.discard();
            engine::reset();
            seen = requested;
            mm::Ring<Frame>::publish(ready, seen);
        }
        if (seen && output.size() < 256 && !render()) {
            mm::Ring<Frame>::publish(fault, 1);
            return;
        }
    }
}
struct Audio {
    PacketClock clock;
    unsigned under{}, over{}, captures{}, peak{}, micPhase{}, outPhase{}, packets{};
    // 48 kHz VM. Use fractional phase to bridge a 44.1 kHz codec.
    unsigned playback(const Mode& m, Byte* dst) {
        unsigned n = clock.frames(m);
        if (n * m.stride() > m.maxBytes || n > 49)
            return 0;
        Frame pcm[56]{};
        unsigned start = outPhase;
        unsigned need = (outPhase + n * 48000) / m.rate;
        outPhase = (outPhase + n * 48000) % m.rate;
        if (!output.pop(pcm, need))
            ++under;
        for (unsigned i = 0, index = 0; i < n; ++i) {
            auto& sample = pcm[index];
            pack(dst, m.fmt, sample.sample[0] / 4, sample.sample[1] / 4);
            dst += m.stride();
            start += 48000;
            do {
                ++index;
                start -= m.rate;
            } while (start >= m.rate);
        }
        return n * m.stride();
    }
    void capture(const Mode& m, Bytes data) {
        if (data.size() % m.stride())
            return;
        ++captures;
        for (unsigned i = 0; i < data.size(); i += m.stride()) {
            int level = unpack(data.data() + i, m.fmt, 0);
            peak = std::max(peak, unsigned(level < 0 ? -level : level));
            if (!micLevel)
                continue;
            Frame f{};
            for (int c = 0; c < 2; ++c)
                f.sample[c] = int(unpack(data.data() + i, m.fmt, c)) * int(micLevel) / 128;
            micPhase += 48000;
            while (micPhase >= m.rate) {
                if (!input.push(&f, 1))
                    ++over;
                micPhase -= m.rate;
            }
        }
    }
};
} // namespace player
