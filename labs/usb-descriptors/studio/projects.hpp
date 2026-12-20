#pragma once
#include "live.hpp"
#include <algorithm>
#include <bit>
#include <new>
#include <cstdio>
#include <type_traits>
#ifndef MM_STUDIO_SIM
#include "hardware/flash.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#endif

namespace studio::projects {
// A versioned little-endian wire record. All fields are fixed width and
// padding-free. Follow with four DVMs, script source and the SQP1 score.
// Never serialize jobs, heap pointers, stack, active notes or filter history.
constexpr unsigned magic = 0x31534d4d, capacity = 18 * 1024;
enum { Play = 1, Tour = 2, Script = 4, Empty = 8 };
struct Header {
    uint32_t signature, crc, generation, length, flags, script, sizes[4];
    Setup controls;
};
static_assert(std::endian::native == std::endian::little);
static_assert(sizeof(Setup) == 40 * 4 + 256 && sizeof(Header) == sizeof(Setup) + 40);
static_assert(std::is_trivially_copyable_v<Header>);
static_assert(sizeof(Header) + 4 * 2048 + 1536 + 6413 <= capacity);
constexpr unsigned offsets[] = {0x1f0000, 0x1f8000};
inline uint8_t* buf;
inline unsigned used, expected, flags;
inline int newest = -1;
inline bool stored;
inline uint32_t checksum(const uint8_t* src, unsigned length) {
    uint32_t crc = ~0u;
    for (unsigned i = 8; i < length; i++) {
        crc ^= src[i];
        for (unsigned j = 0; j < 8; j++)
            crc = (crc >> 1) ^ (0xedb88320u & -(crc & 1u));
    }
    return ~crc;
}
#ifdef MM_STUDIO_SIM
// The worker persists only the newest validated record in browser storage.
alignas(4) inline uint8_t flash[2][32768];
inline const Header* bank(unsigned n) {
    return reinterpret_cast<const Header*>(flash[n]);
}
#else
inline const Header* bank(unsigned n) {
    return reinterpret_cast<const Header*>(XIP_BASE + offsets[n]);
}
#endif
inline bool valid(const Header* h, unsigned length) {
    if (length < sizeof(Header) || length > capacity || h->signature != magic || h->length != length ||
        h->crc != checksum(reinterpret_cast<const uint8_t*>(h), length))
        return false;
    if (h->flags == Empty)
        return length == sizeof(Header);
    auto& c = h->controls;
    if (h->flags > 7 || c.bank > 1 || c.preset > 5 || c.song > 5 || c.arp > 8 || c.minor > 127 ||
        h->script > 1536 || c.desk.master > 127)
        return false;
    if (c.bank && h->sizes[1])
        return false;
    for (auto k : c.fxKnobs)
        if (k > 255)
            return false;
    for (unsigned i = 0; i < 2; i++) {
        if (c.program[i] > 4 || c.desk.buses[2 * i] > 5 || c.desk.buses[2 * i + 1] > 127 ||
            (c.desk.buses[2 * i] == 4 && (i || !h->sizes[3])))
            return false;
        for (auto k : c.cc[i])
            if (k > 128)
                return false;
    }
    for (unsigned i = 0; i < 11; i++) {
        if (c.routes[i] > 255 || (i == 10 && (c.routes[i] & 64)) || (i > 1 && i < 10 && (c.routes[i] & 160)))
            return false;
        if (i < 7 && (c.desk.strips[i] & ~0x17f7fu || c.desk.audio[i] > 15 ||
                      (i == 5 && (c.desk.audio[i] & 4)) || (i == 6 && (c.desk.audio[i] & 12))))
            return false;
    }
    unsigned bytes = sizeof(Header);
    for (auto n : h->sizes) {
        if (n > 2048)
            return false;
        bytes += n;
    }
    if (bytes + h->script >= length)
        return false;
    auto* text = reinterpret_cast<const uint8_t*>(h) + bytes;
    for (unsigned i = 0; i < h->script; i++)
        if (text[i] > 126 || (text[i] < 32 && text[i] != 10 && text[i] != 13 && text[i] != 9))
            return false;
    return true;
}
inline void scan() {
    newest = -1;
    for (int i = 0; i < 2; i++)
        if (valid(bank(i), bank(i)->length) &&
            (newest < 0 || int32_t(bank(i)->generation - bank(newest)->generation) > 0))
            newest = i;
    stored = newest >= 0 && bank(newest)->flags != Empty;
}
// Explicit saves only. Two independent 32 KiB reservations, one logical
// boot project. Only touch erased media or our own earlier Studio records.
inline bool available(unsigned i) {
    auto* h = bank(i);
    if (valid(h, h->length))
        return true;
    auto* words = reinterpret_cast<const uint32_t*>(h);
    for (unsigned n = 0; n < 32768 / 4; n++)
        if (words[n] != 0xffffffff)
            return false;
    return true;
}
inline bool persist() {
    int index = newest < 0 ? 0 : 1 - newest;
    if (!available(index)) {
        if (newest >= 0 || !available(1))
            return false;
        index = 1;
    }
    auto* h = reinterpret_cast<Header*>(buf);
    h->generation = newest < 0 ? 1 : bank(newest)->generation + 1;
    h->crc = checksum(buf, h->length);
    if (!valid(h, h->length))
        return false;
    unsigned size = (h->length + 255) & ~255u;
    memset(buf + h->length, 255, size - h->length);
#ifdef MM_STUDIO_SIM
    memset(flash[index], 255, sizeof flash[index]);
    memcpy(flash[index], buf, size);
#else
    // Both cores run from XIP, including the USB service interrupt. Lock
    // out core 1 and mask core 0 interrupts during each flash operation.
    if (!multicore_lockout_start_timeout_us(100000))
        return false;
    auto irq = save_and_disable_interrupts();
    flash_range_erase(offsets[index], (size + 4095) & ~4095u);
    flash_range_program(offsets[index], buf, size);
    restore_interrupts(irq);
    multicore_lockout_end_blocking();
#endif
    scan();
    return newest == index && bank(index)->generation == h->generation;
}
inline bool snapshot(bool clear) {
    uint32_t show[5];
    showStatus(show);
    flags = (show[4] ? Play : 0) | (arranged ? Tour : 0) | (scripted() ? Script : 0);
    band::stop();
    duet::close();
    duet::UsbWindow pump;
    auto* h = new (buf) Header{};
    h->signature = magic;
    h->flags = clear ? unsigned(Empty) : flags;
    h->length = sizeof(Header);
    if (!clear) {
        h->controls = cfg;
        for (unsigned i = 0; i < 4; i++) {
            const auto& image = session.programs[i];
            h->sizes[i] = image.size;
            memcpy(buf + h->length, image.data, image.size);
            h->length += image.size;
        }
        h->script = strlen(session.script);
        memcpy(buf + h->length, session.script, h->script);
        h->length += h->script;
        unsigned n = capacity - h->length;
        if (!save(buf + h->length, n))
            return false;
        h->length += n;
    }
    h->crc = checksum(buf, h->length);
    used = h->length;
    return true;
}
inline bool rebuild() {
    auto minor = cfg.minor;
    uint32_t knobs[3];
    std::copy_n(cfg.fxKnobs, 3, knobs);
    if (!factory(cfg.bank) || !resetChord())
        return false;
    clearFx();
    for (unsigned i = 0; i < 4; i++) {
        auto& p = session.programs[i];
        if (p.size && !band::load(p.data, p.size, i + 1))
            return false;
    }
    cfg.minor = minor;
    std::copy_n(knobs, 3, cfg.fxKnobs);
    return true;
}
inline bool recall(const Header* h, unsigned length, bool launch = true) {
    {
        duet::UsbWindow pump;
        if (!valid(h, length) || h->flags == Empty)
            return false;
    }
    band::stop();
    duet::close();
    unsigned resume = h->flags;
    auto* bytes = reinterpret_cast<const uint8_t*>(h);
    unsigned n = sizeof(Header);
    for (auto k : h->sizes)
        n += k;
    {
        duet::UsbWindow pump;
        if (!restore(bytes + n + h->script, length - n - h->script))
            return false;
    }
    cfg = h->controls;
    memcpy(session.script, bytes + n, h->script);
    session.script[h->script] = 0;
    n = sizeof(Header);
    for (unsigned i = 0; i < 4; i++) {
        auto& p = session.programs[i];
        p.size = h->sizes[i];
        memcpy(p.data, bytes + n, p.size);
        n += p.size;
    }
    // Source may occupy the leased stack. No reads through h below this point.
    if (!pauseEngine(true))
        return false;
    bool ok = runBig(rebuild);
    if (!pauseEngine(false) || !ok)
        return false;
    restorePanel();
    legacyJob = resume & Script;
    if (!launch)
        return true;
    // Older Tide/Afterglow exports could set both flags for a single job.
    attachScore((resume & Tour) && !legacyJob);
    if (resume & Play)
        begin(cfg.preset, arranged);
    return !(resume & Script) || script(session.script);
}
} // namespace studio::projects
