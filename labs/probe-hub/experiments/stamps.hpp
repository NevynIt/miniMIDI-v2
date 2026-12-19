// Frame numbers in slot 4 are absolute since arm. Slot 5 returns A's MIDI event.
// Precompute the fixed prefix of each CRC to leave CPU time for the USB tasks.
#pragma once
#include <cstdint>

namespace stamps {
constexpr unsigned depth = 256;
constexpr uint32_t none = UINT32_MAX;
struct Codec {
    uint32_t table[256], prefix[3][32];

    uint32_t step(uint32_t crc, uint32_t word) const {
        crc ^= word;
        for (unsigned j = 0; j < 4; ++j)
            crc = (crc >> 8) ^ table[crc & 255];
        return crc;
    }
    void prepare(const uint32_t (&frames)[3][32][8]) {
        for (unsigned k = 0; k < 256; ++k) {
            uint32_t c = k;
            for (unsigned j = 0; j < 8; ++j)
                c = (c >> 1) ^ ((c & 1) ? 0xedb88320u : 0);
            table[k] = c;
        }
        for (unsigned i = 0; i < 3; ++i)
            for (unsigned k = 0; k < 32; ++k) {
                uint32_t c = UINT32_MAX;
                for (unsigned j = 0; j < 4; ++j)
                    c = step(c, frames[i][k][j]);
                prefix[i][k] = c;
            }
    }
    uint32_t checksum(unsigned lane, unsigned pos, uint32_t stamp, uint32_t event) const {
        uint32_t crc = step(prefix[lane][pos & 31], stamp);
        return ~step(step(crc, event), 0x0000ffff);
    }
};
struct Returns {
    uint32_t good, stale, out_of_order, playing, first_stale, max_delay;
    void receive(uint32_t frame, unsigned lead, uint32_t stamp, uint32_t event) {
        if (frame < lead && stamp == none)
            return;
        if (stamp != none && frame >= stamp && frame - stamp > max_delay)
            max_delay = frame - stamp;
        if (stamp == none || frame - stamp != lead) {
            if (!stale)
                first_stale = frame;
            ++stale;
            return; // Never dispatch an event from the previous DMA revolution.
        }
        ++good;
        switch (event >> 24) {
        case 9:
            out_of_order += playing;
            playing = 1;
            break;
        case 8:
            out_of_order += !playing;
            playing = 0;
            break;
        }
    }
};
} // namespace stamps
