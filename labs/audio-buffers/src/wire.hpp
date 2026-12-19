#pragma once
#include "music.hpp"

namespace mm {
enum Board : unsigned { A, B, C };
constexpr unsigned Words = 8, Channels = 2 * Words;
struct Wire {
    uint32_t data[Frames][Words];
    uint16_t get(unsigned frame, unsigned ch) const {
        return uint16_t(data[frame][ch / 2] >> ((ch & 1) ? 0 : 16));
    }
    void set(unsigned frame, unsigned ch, uint16_t value) {
        auto &w = data[frame][ch / 2];
        unsigned shift = (ch & 1) ? 0 : 16;
        w = (w & ~(0xffffu << shift)) | (uint32_t(value) << shift);
    }
    void put32(unsigned frame, unsigned ch, uint32_t value) {
        set(frame, ch, uint16_t(value >> 16));
        set(frame + 1, ch, uint16_t(value));
    }
    uint32_t read32(unsigned frame, unsigned ch) const {
        return (uint32_t(get(frame, ch)) << 16) | get(frame + 1, ch);
    }
    // Adler-style two-sum check modulo 65521. Channel 0 also checks the PCM
    // and inactive positions. Omit only the check field itself.
    uint32_t check(bool midi = false) const {
        uint32_t x = 1, y = 0;
        for (unsigned f = 0; f < Frames; f++) {
            for (unsigned c = midi ? 1 : 0; c < (midi ? 2 : Channels); c++) {
                if (c == unsigned(midi) && f >= 30)
                    continue;
                x += get(f, c);
                y += x;
            }
            if ((f & 7) == 7) {
                x %= 65521u;
                y %= 65521u;
            }
        }
        return (y << 16) | x;
    }
    void midi(const Batch &b, unsigned slot) {
        set(0, 1, uint16_t(0x4100 | b.count * 4));
        put32(1, 1, slot);
        for (unsigned i = 0; i < b.count; i++) {
            auto m = b.messages[i];
            set(3 + 2 * i, 1, uint16_t((m.size << 8) | m.status));
            set(4 + 2 * i, 1, uint16_t((m.key << 8) | m.velocity));
        }
        put32(30, 1, check(true));
    }
    bool decode(unsigned slot, Batch &b) const {
        b = {};
        unsigned n = get(0, 1) & 255;
        if (get(0, 1) >> 8 != 0x41 || n > 32 || n % 4 || read32(1, 1) != slot || check(true) != read32(30, 1))
            return false;
        for (unsigned i = 0; i < n / 4; i++) {
            auto a = get(3 + 2 * i, 1), d = get(4 + 2 * i, 1);
            if ((a >> 8) != 3 || ((a & 255) != 0x90 && (a & 255) != 0x80) || (d & 0x8080))
                return false;
            b.append({3, uint8_t(a), uint8_t(d >> 8), uint8_t(d)});
        }
        return true;
    }
    void audio(unsigned channel, const Sample *src) {
        for (unsigned i = 0; i < Frames; i++)
            set(i, channel, uint16_t(src[i]));
    }
    void unpack(unsigned channel, Sample *dst) const {
        for (unsigned i = 0; i < Frames; i++)
            dst[i] = Sample(get(i, channel));
    }
    static uint16_t assignment(Board sender, unsigned ch) {
        if (ch == 1)
            return sender == A ? 0x0201 : 0x0101;
        return (sender == C && ch == 2) ? 0x0102 : 0;
    }
    void seal(Board sender, unsigned slot, unsigned lead, Receipt r = {}) {
        bool map = slot % 150 == 0;
        set(0, 0, map ? 2 : 1); // flags in high byte, type in low byte
        set(1, 0, uint16_t((sender << 8) | (map ? 38 : 8)));
        put32(2, 0, slot);
        set(4, 0, uint16_t(0x5200 | lead));
        set(5, 0, r.stamp);
        set(6, 0, uint16_t((r.on << 8) | r.off));
        set(7, 0, r.held);
        if (map)
            for (unsigned c = 1; c < Channels; c++)
                set(7 + c, 0, assignment(sender, c));
        put32(30, 0, check());
    }
    bool valid(Board sender, unsigned slot, unsigned lead) const {
        bool map = slot % 150 == 0;
        if (get(0, 0) != (map ? 2 : 1) || get(1, 0) != ((sender << 8) | (map ? 38 : 8)) ||
            read32(2, 0) != slot || get(4, 0) != (0x5200 | lead) || read32(30, 0) != check())
            return false;
        if (map)
            for (unsigned c = 1; c < Channels; c++)
                if (get(7 + c, 0) != assignment(sender, c))
                    return false;
        return true;
    }
    Receipt receipt() const {
        return {get(5, 0), uint8_t(get(6, 0) >> 8), uint8_t(get(6, 0)), uint8_t(get(7, 0))};
    }
};
static_assert(sizeof(Wire) == 1024);
} // namespace mm
