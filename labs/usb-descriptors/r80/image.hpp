#pragma once
#include <cstdint>
#include <cstring>
#include "mbedtls/sha256.h"

namespace r80 {
using Byte = uint8_t;
constexpr unsigned sector = 4096, page = 256, capacity = 0x1e0000;
constexpr unsigned base(unsigned slot) {
    return slot ? 0x210000 : 0x10000;
}
constexpr unsigned meta(unsigned slot) {
    return slot ? 0xf000 : 0xe000;
}
constexpr uint32_t magic = 0x3038524d, trial = 0x54525931, healthy = 0x474f4f44;
constexpr char boardTag[] = "miniMIDI-R80-WeAct-RP2350B/v1";
constexpr unsigned tagOffset = 0x200;
static_assert(base(0) + capacity == 0x1f0000 && base(1) + capacity < 0x400000);
// Only a responding foreground and a recent audio tick can feed the watchdog.
// A trial additionally needs two continuous seconds before the one-time mark.
enum class Health { wait, confirm, feed };
struct BootHealth {
    bool trialBoot;
    uint32_t since, previous;
    Health tick(uint32_t nowMs, uint32_t pulseAgeUs, bool ready) {
        bool ok = ready && pulseAgeUs < 250000;
        if (!ok || uint32_t(nowMs - previous) >= 250)
            since = nowMs;
        previous = nowMs;
        if (!ok)
            return Health::wait;
        if (!trialBoot)
            return Health::feed;
        return uint32_t(nowMs - since) >= 2000 ? Health::confirm : Health::wait;
    }
};
inline uint32_t crc(const void* ptr, unsigned n) {
    auto p = static_cast<const Byte*>(ptr);
    uint32_t x = ~0u;
    while (n--) {
        x ^= *p++;
        for (int i = 0; i < 8; i++)
            x = (x >> 1) ^ (0xedb88320u & -(x & 1u));
    }
    return ~x;
}
struct Record {
    uint32_t tag, slot, generation, length;
    Byte hash[32];
    uint32_t check;
    bool valid(unsigned bank) const {
        return tag == magic && slot == bank && length >= sector && length <= capacity &&
               length % sector == 0 && check == crc(this, 48);
    }
};
static_assert(sizeof(Record) == 52);
inline bool imageStart(const Byte* first, unsigned slot, unsigned size) {
    uint32_t sp, pc;
    memcpy(&sp, first, 4);
    memcpy(&pc, first + 4, 4);
    auto origin = 0x10000000u + base(slot);
    return slot < 2 && size >= sector && size <= capacity && size % sector == 0 && sp == 0x20080000 &&
           (pc & 1) && pc >= origin + tagOffset + sizeof(boardTag) && pc < origin + size &&
           memcmp(first + tagOffset, boardTag, sizeof boardTag) == 0;
}
inline bool digest(const Byte* p, unsigned length, const Byte* expected) {
    Byte out[32];
    return !mbedtls_sha256_ret(p, length, out, 0) && !memcmp(out, expected, 32);
}
// Two independent NOR journals, one per slot. Every page programmed at most
// once per erase. A torn attempt counts as spent. Only a full health page wins.
template <class Flash> struct Banks {
    Flash& flash;
    Record read(unsigned slot) const {
        Record r;
        memcpy(&r, flash.at(meta(slot)), sizeof r);
        return r;
    }
    bool marked(unsigned slot, unsigned offset, uint32_t value) const {
        auto p = flash.at(meta(slot) + offset);
        for (unsigned i = 0; i < page; i += 4)
            if (memcmp(p + i, &value, 4))
                return false;
        return true;
    }
    bool confirmed(unsigned slot) const { return marked(slot, page * 2, healthy); }
    bool mark(unsigned slot, unsigned offset, uint32_t value) {
        alignas(4) uint32_t buf[page / 4];
        for (auto& n : buf)
            n = value;
        return flash.write(meta(slot) + offset, reinterpret_cast<const Byte*>(buf), page, false) &&
               marked(slot, offset, value);
    }
    bool publish(const Record& r) {
        if (r.slot > 1 || !r.valid(r.slot))
            return false;
        alignas(4) Byte buf[page];
        memset(buf, 0xff, page);
        memcpy(buf, &r, sizeof r);
        return flash.write(meta(r.slot), buf, page, false);
    }
    bool matches(const Record& r) const {
        if (r.slot > 1 || !r.valid(r.slot))
            return false;
        auto p = flash.at(base(r.slot));
        return imageStart(p, r.slot, r.length) && digest(p, r.length, r.hash);
    }
    int choose() {
        Record records[] = {read(0), read(1)};
        unsigned first =
            records[1].valid(1) && (!records[0].valid(0) || records[1].generation > records[0].generation);
        for (unsigned i = 0; i < 2; ++i) {
            unsigned slot = first ^ i;
            if (!records[slot].valid(slot))
                continue;
            bool ok = confirmed(slot);
            if (!ok && !marked(slot, page, 0xffffffffu))
                continue;
            if (!matches(records[slot]))
                continue;
            if (ok || mark(slot, page, trial))
                return int(slot);
        }
        return -1;
    }
};
} // namespace r80
