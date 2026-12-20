#pragma once
#include "abi.hpp"
#include <cstring>

// Trusted build, little-endian M33. Only the setup owner can change a parked pool.
namespace r35 {
#ifndef R35_PAGES
#define R35_PAGES 64
#endif
constexpr unsigned Page = 1024, Pages = R35_PAGES, Owners = 64, Parts = 9, Targets = 8;
static_assert(Pages > 0 && Pages <= 64);
enum Id { Lookup, Gain, Two, One, Five, Parallel, Programs, Sine, Interpreter };
enum Result { Ok, Busy, Missing, Full, Fragmented, BadImage, BadRequest };
struct Part {
    uint32_t checksum;
    uint16_t offset, bytes, deps, first, count, entry, step, patch;
};
struct Fix {
    uint16_t at, target, add;
};
struct Directory {
    uint32_t abi, fixes;
    Part part[Parts];
    Fix fix[96];
};
static_assert(sizeof(Part) == 20 && sizeof(Fix) == 6);
inline uint32_t digest(const void *p, unsigned bytes) {
    auto src = static_cast<const uint8_t *>(p);
    uint32_t h = 2166136261;
    while (bytes--)
        h = (h ^ *src++) * 16777619u;
    return h;
}
extern uint8_t arena[Pages * Page];
struct Run {
    uint8_t start, pages;
};
struct Layout {
    Run run[Owners];
    // One byte per page on the setup stack. Never allocate in the audio path.
    Result place(unsigned id, unsigned n) {
        uint8_t used[Pages]{};
        for (auto r : run)
            for (unsigned k = r.start; k < r.start + r.pages; k++)
                used[k] = 1;
        unsigned total = 0, streak = 0;
        for (unsigned i = 0; i < Pages; i++) {
            if (used[i]) {
                streak = 0;
                continue;
            }
            total++;
            if (++streak == n) {
                run[id] = {uint8_t(i + 1 - n), uint8_t(n)};
                return Ok;
            }
        }
        return total < n ? Full : Fragmented;
    }
};
struct Binding {
    Entry35 entry;
    const void *code;
    Operator kernel;
    unsigned call(Word35 *op, unsigned &env, bool down, int32_t *sum, void *work) const {
        Block35 b{op, &env, sum, down, work, code, kernel};
        return entry(&b);
    }
};
struct Pool {
    Layout live;
    Binding bound[Targets];
    const uint8_t *base;
    const Directory *dir;
    unsigned roots, loaded, moved, patched;
    bool kit, running;

    // The setup owner pins the exact immutable manifest and build-specific imports.
    Result open(const uint8_t *card, const Directory *d, uint32_t expected, bool bundle) {
        if (running || dir)
            return Busy;
        if (d->abi != 0x350001 || d->fixes > 96 ||
            digest(d, 8 + Parts * sizeof(Part) + d->fixes * sizeof(Fix)) != expected)
            return BadImage;
        for (unsigned i = 0; i < Parts; i++) {
            auto &p = d->part[i];
            if (!p.bytes || p.offset + p.bytes > 65536 || p.first + p.count > d->fixes ||
                p.deps >= (1u << Parts))
                return BadImage;
            for (unsigned j = p.first; j < p.first + p.count; j++) {
                auto f = d->fix[j];
                if ((f.at & 3) || f.at + 4 > p.bytes || f.target >= Parts ||
                    f.add >= d->part[f.target].bytes || (f.target != i && !(p.deps & (1u << f.target))))
                    return BadImage;
            }
        }
        base = card;
        dir = d;
        kit = bundle;
        return Ok;
    }
    unsigned owner(unsigned i) const { return kit && i < Programs ? 0 : i; }
    unsigned bytes(unsigned i) const {
        auto &p = dir->part[kit && i == Lookup ? Parallel : i];
        return p.offset + p.bytes - dir->part[i].offset;
    }
    uint8_t *address(unsigned i) const {
        unsigned id = owner(i);
        return arena + live.run[id].start * Page + (dir->part[i].offset - dir->part[id].offset);
    }
    unsigned closure(unsigned mask) const {
        unsigned want = kit && mask ? (1u << Programs) - 1 : 0;
        for (unsigned i = 0; i < Targets; i++)
            if (mask & (1u << i)) {
                want |= 1u << (Two + i % 4);
                if (i >= 4)
                    want |= (1u << Programs) | (1u << Interpreter);
            }
        unsigned old;
        do {
            old = want;
            for (unsigned i = 0; i < Parts; i++)
                if (want & (1u << i))
                    want |= dir->part[i].deps;
        } while (old != want);
        return want;
    }
    void bind() {
        patched = 0;
        for (unsigned i = 0; i < Parts; i++)
            if (loaded & (1u << i)) {
                auto &p = dir->part[i];
                for (unsigned j = p.first; j < p.first + p.count; j++) {
                    auto f = dir->fix[j];
                    auto dest = address(f.target) + f.add; // Thumb bit retained in addend
                    std::memcpy(address(i) + f.at, &dest, 4);
                    patched++;
                }
            }
        for (unsigned i = 0; i < Targets; i++) {
            bound[i] = {};
            if (!(roots & (1u << i)))
                continue;
            unsigned fm = Two + i % 4, entry = i < 4 ? fm : unsigned(Interpreter);
            bound[i].entry = reinterpret_cast<Entry35>(address(entry) + dir->part[entry].entry);
            if (i >= 4) {
                bound[i].kernel = reinterpret_cast<Operator>(address(fm) + dir->part[fm].step);
                bound[i].code = address(Programs) + dir->part[fm].patch;
            }
        }
#if defined(__arm__)
        __asm volatile("dsb sy\n isb sy" ::: "memory");
#endif
    }
    Result select(unsigned mask, unsigned unavailable = 0) {
        if (running)
            return Busy;
        if (!dir || mask >= (1u << Targets))
            return BadRequest;
        auto want = closure(mask);
        if (want & unavailable)
            return Missing;
        Layout next = live;
        unsigned total = 0;
        for (unsigned i = 0; i < Owners; i++) {
            if (i < Parts && !(want & (1u << i)))
                next.run[i] = {};
            total += next.run[i].pages;
        }
        for (unsigned i = 0; i < Parts; i++)
            if ((want & ~loaded) & (1u << i)) {
                auto &p = dir->part[i];
                if (digest(base + p.offset, p.bytes) != p.checksum)
                    return BadImage;
                if (owner(i) == i)
                    total += (bytes(i) + Page - 1) / Page;
            }
        if (total > Pages)
            return Full;
        for (unsigned i = 0; i < Parts; i++)
            if (((want & ~loaded) & (1u << i)) && owner(i) == i) {
                auto ready = next.place(i, (bytes(i) + Page - 1) / Page);
                if (ready != Ok)
                    return ready;
            }
        // All fallible work is finished. The simulated card remains mapped and immutable.
        live = next;
        for (unsigned i = 0; i < Parts; i++)
            if ((want & ~loaded) & (1u << i)) {
                auto &p = dir->part[i];
                std::memcpy(address(i), base + p.offset, p.bytes);
            }
        loaded = want;
        roots = mask;
        bind();
        return Ok;
    }
    // Opaque test data owners exercise multi-page holes, overlap and byte preservation.
    Result reserve(unsigned id, unsigned n) {
        if (running)
            return Busy;
        if (id < Parts || id >= Owners || n > Pages)
            return BadRequest;
        auto &r = live.run[id];
        if (!n) {
            r = {};
            return Ok;
        }
        if (r.pages)
            return BadRequest;
        auto rc = live.place(id, n);
        if (rc == Ok)
            std::memset(arena + Page * r.start, id, n * Page);
        return rc;
    }
    Result compact() {
        if (running)
            return Busy;
        if (!dir)
            return BadRequest;
        unsigned next = 0;
        moved = 0;
        // Visit by OLD start. Every destination is lower or equal. No second arena.
        for (unsigned page = 0; page < Pages; page++)
            for (auto &r : live.run) {
                if (!r.pages || r.start != page)
                    continue;
                if (next != page) {
                    std::memmove(arena + next * Page, arena + page * Page, r.pages * Page);
                    moved += r.pages;
                    r.start = next;
                }
                next += r.pages;
                break;
            }
        bind();
        return Ok;
    }
};
} // namespace r35
