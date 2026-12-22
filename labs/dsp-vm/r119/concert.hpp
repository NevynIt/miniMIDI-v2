// Offline only. Independent R120 circular buffers hold the three GP lines.
// A gap hides a receiver snapshot, never stops the sender or rewinds a voice.
#pragma once
#include "station.hpp"
#include "ring.hpp"

namespace r119 {
constexpr unsigned gapStart = 2250, gapEnd = 2750; // milliseconds into the phrase
constexpr unsigned samples = blocks * Frames * 2;

struct Concert {
    Station<Role::A> a;
    Station<Role::B> b;
    Station<Role::C> c;
    r120::Ring lines[3];
    Wire rx[3], tx[3];
    uint32_t take = 0;
    void begin(r117::Plan p = settings()) {
        a.begin(++take, p);
        b.begin(take, p);
        c.begin(take, p);
        for (unsigned k = 0; k < Hop; k++) {
            a.prime(k, tx[0]);
            b.prime(k, tx[1]);
            c.prime(k, tx[2]);
            for (unsigned i = 0; i < 3; i++)
                lines[i].write(k, tx[i]);
        }
    }
    void step(unsigned k, uint8_t missing = 0, uint8_t inputLoss = 0) {
        for (unsigned i = 0; i < 3; i++)
            lines[i].read(k, rx[i]);
        a.step(k, &rx[0], missing & r117::B ? nullptr : &rx[1], missing & r117::C ? nullptr : &rx[2], &tx[0]);
        b.step(k, inputLoss & r117::B ? nullptr : &rx[0], &rx[1], &rx[2], &tx[1]);
        c.step(k, inputLoss & r117::C ? nullptr : &rx[0], &rx[1], &rx[2], &tx[2]);
        for (unsigned i = 0; i < 3; i++)
            lines[i].write(k + Hop, tx[i]);
    }
};
enum Track { Dry, Octave, Echo, Main, Count };
struct Take {
    int16_t pcm[Count][samples];
    unsigned missing[2], peakVoices;
    bool render(Concert &band, r117::Plan p, uint8_t gap = 0, uint8_t mute = 0, bool atInput = false) {
        band.begin(p);
        band.a.mute = mute;
        peakVoices = missing[0] = missing[1] = 0;
        for (unsigned k = 0; k < endBlock; k++) {
            const unsigned block = k - startBlock - Hop;
            const uint8_t lost = (block >= gapStart && block < gapEnd) ? gap : 0;
            // Lose the same source interval on either side of the three-block hop.
            const uint8_t upstream = k >= startBlock + gapStart && k < startBlock + gapEnd ? gap : 0;
            band.step(k, atInput ? 0 : lost, atInput ? upstream : 0);
            const auto &out = band.a.output;
            const unsigned voices = band.b.endpoint.worker.active();
            if (voices > peakVoices)
                peakVoices = voices;
            if (block >= blocks)
                continue;
            if (!out.dryValid || out.report.missing != (lost | mute) || out.report.printClips ||
                std::memcmp(&out.print, &out.main, sizeof(Stereo)))
                return false;
            for (unsigned i = 0; i < 2; ++i)
                missing[i] += !!(lost & (2u << i));
            for (unsigned i = 0; i < Frames * 2; i++) {
                const unsigned n = block * Frames * 2 + i;
                pcm[Dry][n] = out.dry.pcm[i];
                pcm[Octave][n] = (mute & r117::B) ? 0 : r117::gain(out.bravo.pcm[i], p.voice);
                pcm[Echo][n] = (mute & r117::C) ? 0 : r117::gain(out.charlie.pcm[i], p.wet);
                pcm[Main][n] = out.main.pcm[i];
                const int sum = pcm[Dry][n] + pcm[Octave][n] + pcm[Echo][n];
                if (sum != out.main.pcm[i])
                    return false;
            }
        }
        return !band.a.rejects && band.b.rejects == (atInput ? missing[0] : 0) &&
               band.c.rejects == (atInput ? missing[1] : 0) && !band.a.clips && !band.a.source.drops &&
               !band.a.source.limited && band.a.source.hits && !band.b.endpoint.worker.active();
    }
};
} // namespace r119
