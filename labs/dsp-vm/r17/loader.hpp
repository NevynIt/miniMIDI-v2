#pragma once
#include "abi.hpp"
#include <cstring>
#ifdef R17_ARM_SLOTS
#if !PICO_RP2350 || !defined(__ARM_ARCH_8M_MAIN__) || !defined(__THUMBEL__) ||                               \
    !defined(__ARM_FEATURE_DSP) || defined(__ARM_PCS_VFP) || __ARM_FEATURE_CMSE != 3
#error R17 executable slots require the RP2350 secure Arm softfp profile
#endif
#endif

namespace r17 {
constexpr unsigned Page = 2048, A = 0x2007d000, B = A + Page;
enum File { Glass, WireFM, Mist, M0, Hard, Hang, Empty };
enum Error {
    Ok,
    Short,
    Target,
    ABI,
    Version,
    Import,
    Bounds,
    Integrity,
    Occupied,
    Fixed,
    Unlisted,
    EmptySlot
};
struct Header {
    U magic, format, board, isa, abi, context, host, needs, id, base, mode, size, code, word, entry, check;
};
static_assert(sizeof(Header) == 64);
#ifdef R17_RECOVERY_TRIAL
alignas(4) inline uint8_t card[6][Page];
#else
alignas(4) inline constexpr uint8_t card[][Page] = {
#include "card.inc"
};
#endif
constexpr unsigned files = sizeof card / Page;
inline U hash(const uint8_t *page, unsigned bytes) {
    U h = 2166136261u;
    for (unsigned i = 0; i < 60; i++)
        h = (h ^ page[i]) * 16777619u;
    for (unsigned i = 64; i < 64 + bytes; i++)
        h = (h ^ page[i]) * 16777619u;
    return h;
}

inline U shade(U amount, U dial) { return amount + (((32000 - amount) * dial) >> 7); }
inline const Host api{1, sizeof(Host), shade};
#ifndef R17_ARM_SLOTS
// Only the approved portable C++ equivalents run on the desktop and in WASM.
void dry(Context *);
void wet(Context *);
#endif
struct Slot {
    Entry call = nullptr;
    unsigned id = Empty;
};
struct Loader {
    Slot slots[2]{};
    unsigned active = 2, dial = 0;
#ifndef R17_ARM_SLOTS
    alignas(4) uint8_t model[2][Page];
#endif
    uint8_t *memory(unsigned dst) {
#ifdef R17_ARM_SLOTS
        return reinterpret_cast<uint8_t *>(A + dst * Page);
#else
        return model[dst];
#endif
    }
    // Read four contiguous sectors, validate in a separate buffer, then install.
    // Studio uses built-in fixtures. The RAM trial seals its card before use.
    alignas(4) uint8_t scratch[Page];
    Error stage(unsigned file, unsigned dst, unsigned sectors = 4) {
        if (file >= files || sectors != 4)
            return Short;
        for (unsigned i = 0; i < 4; i++)
            std::memcpy(scratch + i * 512, card[file] + i * 512, 512);
        return load(scratch, Page, dst);
    }
    Error load(const uint8_t *page, unsigned bytes, unsigned dst) {
        if (dst > 1 || bytes != Page)
            return Short;
        if (active == dst)
            return Occupied;
        Header h;
        std::memcpy(&h, page, sizeof h);
        if (h.magic != 0x3149564e || h.format != 1 || h.context != 1 || h.host != api.version)
            return Version;
        if (h.board != 2350 || h.isa != 33)
            return Target;
        if (h.abi != 1)
            return ABI;
        if (h.needs > 1 || (h.needs && (api.bytes < sizeof(Host) || !api.shade)))
            return Import;
        if (h.base != A || h.mode > 2 || h.entry != 1 || h.size > Page - sizeof h || h.code > h.size ||
            h.code < 4 || (h.code | h.size | h.word) & 3 || h.word > h.code - 4)
            return Bounds;
        if (!h.mode && dst)
            return Fixed;
        if (h.check != hash(page, h.size))
            return Integrity;
        U ptr = 0;
        const auto *code = page + sizeof h;
        if (h.mode != 2 && h.word) {
            std::memcpy(&ptr, code + h.word, 4);
            if (ptr != A + h.code || h.code == h.size)
                return Bounds;
        }
        // A byte-for-byte fixture allowlist. The checksum alone does not establish trust.
        if (h.id >= files || std::memcmp(page, card[h.id], Page))
            return Unlisted;
        auto *image = memory(dst);
        std::memcpy(image, code, h.size);
        if (h.mode == 1) {
            ptr += dst * Page;
            std::memcpy(image + h.word, &ptr, 4);
        }
#ifdef R17_ARM_SLOTS
        __asm volatile("dsb sy\n isb sy" ::: "memory");
        Entry call = reinterpret_cast<Entry>(A + dst * Page + h.entry);
#else
        if (h.id == Hang)
            return Unlisted;
        Entry call = h.needs ? wet : dry;
#endif
        slots[dst] = {call, unsigned(h.id)};
        return Ok;
    }
    Error select(unsigned dst) {
        if (dst > 1 || !slots[dst].call)
            return EmptySlot;
        active = dst;
        return Ok;
    }
    void clear() {
        slots[0] = {};
        slots[1] = {};
        active = 2;
        dial = 0;
    }
};
// One render owner. Control changes are serialized between blocks.
inline Loader bank;
inline void render(U *op, unsigned &env, bool held, int32_t *sum) {
    Context c{op, &env, sum, &api, held, bank.dial};
    bank.slots[bank.active].call(&c);
}
} // namespace r17
