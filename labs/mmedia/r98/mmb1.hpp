// MIT · Copyright (c) 2026 NevynIt. See labs/mmedia/LICENSE.
// R98 MMB1 v1. Decode once, off the audio path. Keep the backing bytes immutable
// for the lifetime of the bank and any playing voices. No heap or device I/O.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace mmb1 {
inline constexpr uint32_t rate = 24000;
inline constexpr size_t sd_limit = 65536, flash_limit = 16384;
inline constexpr unsigned slots = 10, reed = 8, halo = 9;
// APC Live r68/drums.hpp. Select by drumSound / 8, independently of tempo.
inline constexpr uint8_t tuning_q7[8] = {128, 93, 158, 112, 188, 78, 144, 211};

inline uint16_t le16(const uint8_t *p) { return uint16_t(p[0] | (unsigned(p[1]) << 8)); }
inline uint32_t le32(const uint8_t *p) { return le16(p) | (uint32_t(le16(p + 2)) << 16); }
inline uint32_t crc32(const uint8_t *p, size_t n) {
    uint32_t crc = 0xffffffffu;
    while (n--) {
        crc ^= *p++;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
    }
    return ~crc;
}

struct Sample {
    const uint8_t *pcm;
    uint32_t frames;
    uint8_t root;
    // Byte access also works on an unaligned bank and a big-endian host.
    int16_t at(uint32_t i) const {
        if (i >= frames)
            return 0;
        const int32_t x = le16(pcm + 2 * i);
        return int16_t(x < 32768 ? x : x - 65536);
    }
};
struct Bank {
    Sample sounds[slots]{};
    const Sample *find(unsigned id) const {
        return id < slots && sounds[id].frames ? &sounds[id] : nullptr;
    }
};
enum class Error {
    ok,
    size,
    magic,
    version,
    count,
    crc,
    id,
    root,
    reserved,
    offset,
    frames,
    overlap
};

// On failure leave out untouched. Publish on success at a block boundary.
inline Error decode(const uint8_t *p, size_t n, Bank &out) {
    if (!p || n < 16 || n > sd_limit || le32(p + 8) != n)
        return Error::size;
    if (le32(p) != 0x31424d4du)
        return Error::magic; // MMB1
    if (le16(p + 4) != 1)
        return Error::version;
    const unsigned count = le16(p + 6), end = 16 + 12 * count;
    if (!count || count > slots || end > n)
        return Error::count;
    if (crc32(p + 16, n - 16) != le32(p + 12))
        return Error::crc;
    Bank next{};
    for (unsigned i = 0; i < count; ++i) {
        const auto *e = p + 16 + 12 * i;
        const uint32_t offset = le32(e + 4), frames = le32(e + 8);
        if (e[0] >= slots || next.find(e[0]))
            return Error::id;
        if (e[1] > 127)
            return Error::root;
        if (le16(e + 2))
            return Error::reserved;
        if ((offset & 1) || offset < end || offset > n)
            return Error::offset;
        if (!frames || frames > (n - offset) / 2)
            return Error::frames;
        const auto *start = p + offset;
        for (const Sample &s : next.sounds)
            if (s.frames && start < s.pcm + 2 * s.frames && s.pcm < start + 2 * frames)
                return Error::overlap;
        next.sounds[e[0]] = {start, frames, e[1]};
    }
    out = next;
    return Error::ok;
}
} // namespace mmb1
