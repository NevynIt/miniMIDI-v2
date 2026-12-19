#pragma once
#include <cstdint>
#include <cstring>

namespace mm {
constexpr unsigned Rate = 48000, Frames = 32, SlotsPerSecond = Rate / Frames;
constexpr unsigned Slots = 5 * SlotsPerSecond, Delay = 375, DefaultLead = 2;
constexpr unsigned Future = 3;
using Sample = int16_t;
using Block = Sample[Frames];

inline Sample pcm(int v) { return Sample(v < -32768 ? -32768 : v > 32767 ? 32767 : v); }

// A continuous mono array. Only the address wraps. A whole slot never straddles the end.
template <unsigned Bits> struct Track {
    static_assert(Bits == 8 || Bits == 10 || Bits == 12 || Bits == 14);
    static constexpr unsigned Size = 1u << Bits, Depth = Size / Frames, History = Depth - 1 - Future;
    Sample cells[Size]{};
    Sample *at(uint32_t slot, int32_t sample = 0) {
        return cells + ((slot * Frames + uint32_t(sample)) & (Size - 1));
    }
    void advance(uint32_t now, unsigned elapsed = 1) {
        if (elapsed >= Depth)
            std::memset(cells, 0, sizeof cells);
        else
            for (unsigned i = 0; i < elapsed; ++i)
                std::memset(at(now + Future - i), 0, sizeof(Block));
    }
    void read(uint32_t first, Sample *dst, unsigned n) const {
        while (n) {
            unsigned off = first & (Size - 1), count = n < Size - off ? n : Size - off;
            std::memcpy(dst, cells + off, count * sizeof(Sample));
            dst += count;
            first += count;
            n -= count;
        }
    }
};

struct Midi {
    uint8_t size, status, key, velocity;
    bool release() const { return (status & 0xf0) == 0x80 || velocity == 0; }
};
struct Batch {
    Midi messages[8]{};
    unsigned count = 0;
    bool append(Midi m) {
        if (count == 8)
            return false;
        messages[count++] = m;
        return true;
    }
};

// "Switchback", an original four-voice test phrase. Slot numbers are absolute
// from arm. Includes isolated transients, chords and a release before a retrigger.
struct Note {
    uint16_t start, length;
    uint8_t pitch, velocity;
};
inline constexpr Note score[] = {
    {600, 140, 62, 107},  {1162, 110, 69, 85},  {1350, 140, 72, 93}, {1537, 200, 74, 113},
    {1912, 160, 65, 84},  {2100, 230, 62, 100}, {2100, 230, 69, 79}, {2475, 180, 60, 94},
    {2850, 180, 65, 105}, {3037, 188, 69, 95},  {3225, 165, 69, 90}, {3412, 165, 72, 106},
    {3600, 270, 77, 105}, {3600, 270, 65, 72},  {3975, 195, 74, 94}, {4350, 130, 72, 92},
    {4537, 140, 69, 98},  {4725, 300, 67, 103}, {5100, 160, 65, 78}, {5287, 145, 64, 80},
    {5475, 465, 50, 82},  {5475, 465, 62, 99},  {5475, 465, 69, 70}, {5475, 465, 77, 64}};
inline Batch schedule(unsigned slot) {
    Batch b;
    for (auto n : score)
        if (slot == unsigned(n.start + n.length))
            b.append({3, 0x80, n.pitch, 0});
    for (auto n : score)
        if (slot == n.start)
            b.append({3, 0x90, n.pitch, n.velocity});
    return b;
}

struct Receipt {
    uint16_t stamp = 0; // original A slot + 1 when an event was applied, zero for no event
    uint8_t on = 0, off = 0, held = 0;
};

// Native instrument on B. No pre-rendered audio or score access. One phase
// accumulator per voice, triangle fundamental, decaying third partial and AR.
class Synth {
    struct Voice {
        uint32_t phase = 0, step = 0;
        int gain = 0, target = 0;
        uint8_t pitch = 0;
        bool down = false;
    };
    Voice voices[6]{};
    static constexpr uint32_t steps[] = { // round(2^32 * Hz / 48000), C3..C6
        11704930, 12400941, 13138339, 13919586, 14747287, 15624207, 16553270, 17537579, 18580418, 19685267,
        20855814, 22095965, 23409859, 24801882, 26276679, 27839171, 29494575, 31248413, 33106541, 35075158,
        37160835, 39370534, 41711627, 44191930, 46819719, 49603764, 52553357, 55678342, 58989149, 62496826,
        66213081, 70150316, 74321671, 78741067, 83423255, 88383859, 93639437};
    static int triangle(uint32_t phase) {
        int p = int((phase + 0x40000000u) >> 16);
        return (p < 32768 ? p : 65535 - p) * 2 - 32767;
    }

  public:
    Receipt apply(unsigned slot, const Batch &batch) {
        Receipt r;
        if (batch.count)
            r.stamp = uint16_t(slot + 1);
        for (unsigned j = 0; j < batch.count; j++) {
            const auto m = batch.messages[j];
            if (m.key < 48 || m.key > 84)
                continue;
            if (m.release()) {
                for (auto &v : voices)
                    if (v.pitch == m.key && v.down)
                        v.down = false;
                ++r.off;
            } else {
                Voice *best = voices;
                for (auto &v : voices) {
                    if (v.pitch == m.key && v.down) {
                        best = &v;
                        break;
                    }
                    if ((best->down && !v.down) || (best->down == v.down && v.gain < best->gain))
                        best = &v;
                }
                *best = {0, steps[m.key - 48], 0, int(m.velocity) * 48, m.key, true};
                ++r.on;
            }
        }
        for (const auto &v : voices)
            r.held += v.down;
        return r;
    }
    Sample next() {
        int sum = 0;
        for (auto &v : voices) {
            if (!v.down && !v.gain)
                continue;
            if (v.down && v.gain < v.target) {
                v.gain += 96;
                if (v.gain > v.target)
                    v.gain = v.target;
            } else if (v.gain) {
                v.gain -= 1 + (v.gain >> (v.down ? 13 : 10));
                v.target = v.gain;
            }
            v.phase += v.step;
            const int partial = (triangle(v.phase * 3u) * v.gain) / 32768;
            sum += ((triangle(v.phase) + partial) * v.gain) / 32768;
        }
        return pcm(sum);
    }
    void render(Sample *output) {
        for (unsigned i = 0; i < Frames; i++)
            output[i] = next();
    }
};

inline void echo(const Sample *dry, const Sample *past, Sample *wet) {
    for (unsigned i = 0; i < Frames; i++)
        wet[i] = pcm(dry[i] + (past[i] * 9) / 16);
}
} // namespace mm
