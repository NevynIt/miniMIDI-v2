#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <cmath>
#include "crc.hpp"

// MMI1 is a little-endian wire format. All tables begin on 4-byte boundaries.
// The caller owns the byte image and validates file identities before activation.
namespace samples {
static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__);
struct Header {
    uint32_t magic, bytes, crc;
    uint16_t files, programs, zones, stride;
    uint32_t strings, reserved[2];
};
struct File {
    uint32_t size, crc, name;
};
struct Preset {
    uint16_t bank, program, first, count;
    uint32_t title;
};
struct Region {
    uint32_t offset, frames, rate, begin, end;
    uint16_t file;
    int16_t cents;
    uint16_t gain, attack, decay, sustain, release, link;
    uint8_t lo, hi, low, high, root, channels, bits, loop, trigger, length, position;
    int8_t pan;
    unsigned stride() const { return channels * (bits / 8); }
    // On frame-aligned PCM, make all pages after the attack whole sectors.
    unsigned lead() const {
        unsigned b = stride();
        return b <= 4 && !(b & (b - 1)) && offset % b == 0 ? (offset % 512) / b : 0;
    }
    bool matches(int key, int vel, bool releaseEvent, unsigned ordinal, unsigned random) const {
        return key >= lo && key <= hi && vel >= low && vel <= high &&
               releaseEvent == bool(trigger & 1) &&
               (length == 1 || (trigger & 2 ? random : ordinal) % length == position - 1u);
    }
};
static_assert(sizeof(Region) == 48 && sizeof(Header) == 32 && sizeof(Preset) == 12 &&
              sizeof(File) == 12);
struct Index {
    const Header *head{};
    const File *files{};
    const Preset *programs{};
    const Region *zones{};
    const char *text(uint32_t pos) const { return reinterpret_cast<const char *>(head) + pos; }
    bool name(uint32_t pos, bool path) const {
        if (pos < head->strings || pos >= head->bytes)
            return false;
        auto start = text(pos);
        for (auto p = start; p < text(head->bytes); ++p) {
            if (!path) {
                if (!*p)
                    return true;
                continue;
            }
            if (!*p || *p == '/') {
                if (p == start || (p - start == 1 && *start == '.') ||
                    (p - start == 2 && start[0] == '.' && start[1] == '.') || p[-1] == '.' ||
                    p[-1] == ' ')
                    return false;
                if (!*p)
                    return true;
                start = p + 1;
            } else if (*p == '\\' || *p == ':' || uint8_t(*p) < 32)
                return false;
        }
        return false;
    }
    bool open(const uint8_t *src, unsigned n) {
        if (n < 32 || !src || (uintptr_t(src) & 3))
            return false;
        const auto &h = *reinterpret_cast<const Header *>(src);
        if (h.magic != 0x31494d4d || h.bytes != n || h.crc != ~update(~0u, src + 12, n - 12) ||
            h.stride != 48 || !h.files || !h.programs || !h.zones || h.strings >= n ||
            h.strings != 32 + 12u * (h.files + h.programs) + 48u * h.zones)
            return false;
        head = &h;
        files = reinterpret_cast<const File *>(src + 32);
        programs = reinterpret_cast<const Preset *>(files + h.files);
        zones = reinterpret_cast<const Region *>(programs + h.programs);
        for (unsigned i = 0; i < h.files; i++)
            if (!files[i].size || !name(files[i].name, true))
                return false;
        unsigned cursor = 0;
        for (unsigned i = 0; i < h.programs; i++) {
            auto p = programs[i];
            if (!name(p.title, false) || !p.count || p.first != cursor || p.count > h.zones - cursor)
                return false;
            cursor += p.count;
        }
        if (cursor != h.zones)
            return false;
        for (unsigned i = 0; i < h.zones; i++) {
            const Region &z = zones[i];
            if (z.file >= h.files || !z.frames || z.rate < 1 || z.rate > 192000 ||
                (z.bits != 16 && z.bits != 24) || !(z.channels == 1 || z.channels == 2) ||
                z.offset > files[z.file].size ||
                z.frames > (files[z.file].size - z.offset) / z.stride() || z.lo > z.hi || z.hi > 127 ||
                z.low > z.high || z.high > 127 || z.root > 127 || z.trigger > 3 || z.sustain > 32767 ||
                !z.position || z.position > z.length || z.pan == -128 ||
                (z.loop && (z.loop != 1 && z.loop != 3)) ||
                (z.loop && (z.begin >= z.end || z.end > z.frames)))
                return false;
        }
        return true;
    }
};

constexpr unsigned Block = 64, PageBytes = 2048, MaxVoices = 16;
#ifndef R12_PAGES
#define R12_PAGES 64
#endif
struct Request {
    unsigned file, offset, size;
};
struct Page {
    const Region *region = nullptr;
    unsigned first = 0, limit = 0, stamp = 0;
    bool pinned = false;
    uint8_t *data = nullptr;
    bool has(const Region &z, unsigned pos) const {
        return region == &z && pos >= first && pos < limit;
    }
};
// Single audio core. The refill path may do storage work between calls to render.
// Staging into a spare buffer keeps a partially read sector invisible at all times.
struct Cache {
    // One fixed arena. The live profile shares it between equal-duration
    // starts for *all* regions and a rolling set of normal stream pages.
    static constexpr unsigned MaxStarts = 128;
    alignas(4) uint8_t pcm[R12_PAGES * PageBytes];
    Page pages[R12_PAGES], starts[MaxStarts];
    const Region *firstZone = nullptr;
    unsigned startCount = 0;
    unsigned count = R12_PAGES, pinned = 0, stamp = 0;
    const Region *pending = nullptr;
    unsigned first = 0, frames = 0;
    Request request{};
    void clear(unsigned capacity = R12_PAGES) {
        count = std::clamp(capacity, 2u, unsigned(R12_PAGES));
        firstZone = nullptr;
        startCount = 0;
        for (unsigned i = 0; i < count; i++) {
            pages[i] = {};
            pages[i].data = pcm + i * PageBytes;
        }
        pending = nullptr;
        pinned = stamp = 0;
    }
    // Called at activation. No note, velocity, program or time is an input.
    // Larger directories still play on demand if the compact table cannot fit.
    template <class Reader> bool prime(const Index &index, unsigned streamPages, Reader read) {
        const unsigned n = index.head->zones;
        if (n > MaxStarts || streamPages >= count || streamPages < 2 || pinned || pending || firstZone)
            return true;
        const unsigned budget = (count - streamPages) * PageBytes;
        uint64_t rate = 0;
        for (unsigned i = 0; i < n; i++)
            rate += index.zones[i].rate * index.zones[i].stride();
        unsigned used = 0;
        for (unsigned i = 0; i < n; i++) {
            const auto &z = index.zones[i];
            unsigned length = std::min(unsigned(z.frames), unsigned(uint64_t(budget) * z.rate / rate));
            if (!length)
                return true;
            auto &start = starts[i];
            start = {&z, 0, length, 0, true, pcm + streamPages * PageBytes + used};
            const unsigned bytes = length * z.stride();
            for (unsigned pos = 0; pos < bytes; pos += PageBytes) {
                Request q{z.file, z.offset + pos, std::min(bytes - pos, PageBytes)};
                if (!read(q, start.data + pos))
                    return false;
            }
            used += bytes;
        }
        startCount = n;
        firstZone = index.zones;
        count = streamPages;
        return true;
    }
    Page *find(const Region &z, unsigned pos) {
        if (firstZone && pos < starts[&z - firstZone].limit)
            return &starts[&z - firstZone];
        for (unsigned i = 0; i < count; i++)
            if (pages[i].has(z, pos))
                return &pages[i];
        return nullptr;
    }
#ifdef R14
    // A partial first refill can meet simultaneous attack deadlines. All
    // subsequent pages begin at a sector boundary on compatible sources.
    struct Grid {
        uint16_t first, step;
    } tails[MaxStarts]{};
    void setGrid(const Index &index, bool shorten) {
        for (unsigned i = 0; i < startCount; ++i) {
            const auto &z = index.zones[i];
            unsigned stride = z.stride(), unit = PageBytes / stride;
            tails[i] = {uint16_t(unit), uint16_t(unit)};
            if (!shorten)
                continue;
            unsigned offset = z.offset + starts[i].limit * stride;
            unsigned step = (stride == 3 || stride == 6) ? 1536u : PageBytes;
            // Do not split a packed frame. Some alignments have no exact
            // solution in one page, so fall back to the original grid.
            for (unsigned n = 1024 - offset % 512; n <= PageBytes; n += 512)
                if (n % stride == 0) {
                    tails[i] = {uint16_t(n / stride), uint16_t(step / stride)};
                    break;
                }
        }
    }
#endif
    bool need(const Region &z, unsigned pos) {
        if (pos >= z.frames)
            return false;
        // A soon-to-play page is valuable even if no sample has touched it yet.
        // Protect the live window from read-ahead evicting itself.
        if (auto p = find(z, pos)) {
            p->stamp = ++stamp;
            return false;
        }
        const unsigned unit = PageBytes / z.stride();
        pending = &z;
        unsigned lead = z.lead(), base = (pos + lead) / unit * unit;
        first = base ? base - lead : 0;
        frames = std::min(base ? unit : unit - lead, unsigned(z.frames) - first);
        if (firstZone) {
            unsigned prefix = starts[&z - firstZone].limit;
#ifdef R14
            auto grid = tails[&z - firstZone];
            if (grid.first && grid.step) {
                unsigned end = prefix + grid.first;
                first = pos < end ? prefix : end + ((pos - end) / grid.step) * grid.step;
                frames = std::min<unsigned>(pos < end ? grid.first : grid.step, z.frames - first);
            } else
#endif
            {
                first = prefix + ((pos - prefix) / unit) * unit;
                frames = std::min(unit, unsigned(z.frames) - first);
            }
        }
        request = {z.file, z.offset + first * z.stride(), frames * z.stride()};
        return true;
    }
    bool supply(const uint8_t *data, unsigned n, bool pin = false) {
        if (!pending || !data || n != request.size || n > PageBytes || (pin && pinned + 2 >= count))
            return false;
        Page *dst = nullptr;
        for (unsigned i = 0; i < count; i++) {
            auto &p = pages[i];
            if (!p.pinned && (!dst || p.stamp < dst->stamp))
                dst = &p;
            if (!p.region)
                break;
        }
        if (!dst)
            return false;
        memcpy(dst->data, data, n);
        dst->region = pending;
        dst->first = first;
        dst->limit = first + frames;
        dst->stamp = ++stamp;
        dst->pinned = pin;
        pinned += pin;
        pending = nullptr;
        return true;
    }
};
struct Stereo {
    int left, right;
};
static inline int decode(const uint8_t *p) { return int16_t(p[0] | (p[1] << 8)); }
static inline Stereo get(const Region &z, const Page &page, unsigned i) {
    const auto *p = page.data + (i - page.first) * z.stride() + (z.bits == 24);
    int l = decode(p);
    return {l, z.channels == 2 ? decode(p + z.bits / 8) : l};
}
struct Envelope {
    enum Phase { Attack, Decay, Sustain, Release };
    Phase phase;
    int32_t level, delta;
    unsigned left;
    void to(int target, unsigned ms) {
        left = std::max(1u, ms * 48);
        delta = ((target << 15) - level) / int(left);
    }
    void start(const Region &z) {
        phase = Attack;
        level = 0;
        to(32767, z.attack);
    }
    void release(const Region &z) {
        phase = Release;
        to(0, z.release);
    }
    bool advance(const Region &z) {
        if (phase == Sustain)
            return true;
        level += delta;
        if (--left)
            return true;
        if (phase == Release)
            return false;
        if (phase == Attack) {
            phase = Decay;
            level = 32767 << 15;
            to(z.sustain, z.decay);
        } else {
            phase = Sustain;
            level = int(z.sustain) << 15;
        }
        return true;
    }
};
struct Key {
    const Preset *owner;
    unsigned id, ordinal, random;
    uint8_t velocity;
    bool down;
};
struct Voice {
    Key held;
    const Region *z = nullptr;
    unsigned pos, frac, step, id, key;
    int left, right;
    bool pedal, released;
    Envelope env;
    bool looping() const { return z->loop == 1 || (z->loop == 3 && !released); }
    unsigned next(unsigned p) const {
        if (looping() && p >= z->end) {
            unsigned over = p - z->end, len = z->end - z->begin;
            return z->begin + (over < len ? over : over % len);
        }
        return p;
    }
};

struct Counts {
    unsigned blocks = 0, attacks = 0, releases = 0, steals = 0, starved = 0, missing = 0, clipped = 0,
             peakVoices = 0, dropped = 0;
};
struct Player {
    Index index{};
    const Preset *preset = nullptr;
    Voice voices[MaxVoices]{};
    Key keys[128]{};
    Cache cache;
    Counts stats;
    unsigned streamKBps = 0, headroom = 0, limit = 8, serial = 0, seed = 72343, lookahead = 4;
    bool whole = true, pedal = false;
    uint16_t lastRegion = 0;
    void silence() {
        for (auto &v : voices)
            v.z = nullptr;
        for (auto &k : keys)
            k = {};
        pedal = false;
    }
    bool load(const uint8_t *data, unsigned n, unsigned bank = 0, unsigned capacity = R12_PAGES) {
        Index next;
        if (!next.open(data, n) || bank >= next.head->programs)
            return false;
        silence();
        cache.clear(capacity);
        index = next;
        preset = index.programs + bank;
        stats = {};
        serial = 0;
        seed = 72343;
        return true;
    }
    bool select(unsigned i) {
        if (!index.head || i >= index.head->programs)
            return false;
        preset = index.programs + i;
        return true;
    }
    unsigned active() const {
        unsigned n = 0;
        for (auto &v : voices)
            n += bool(v.z);
        return n;
    }
    void note(unsigned key, unsigned velocity, bool tail = false) {
        if (!preset || key > 127 || velocity > 127)
            return;
        auto &k = keys[key];
        if (!tail) {
            if (!velocity) {
                off(key);
                return;
            }
            if (k.down)
                off(key);
            k.owner = preset;
            k.id = ++serial;
            k.velocity = velocity;
            k.down = true;
            seed = seed * 1664525u + 1013904223u;
            k.random = seed >> 8;
        }
        const auto ordinal = k.ordinal;
        if (!tail)
            k.ordinal++;
        const unsigned cap = std::clamp(limit, 1u, MaxVoices);
        const Region *matches[MaxVoices];
        unsigned needed = 0;
        for (unsigned i = preset->first; i < preset->first + preset->count; i++) {
            const auto &z = index.zones[i];
            if (z.matches(key, velocity, tail, tail ? ordinal - 1 : ordinal, k.random)) {
                if (needed == cap) {
                    stats.dropped++;
                    if (whole)
                        return;
                    break;
                }
                matches[needed++] = &z;
            }
        }
        if (!needed)
            return;
        // A configured live instrument can retire old tails when a new set of
        // streams would exceed its measured budget. No forecast of the next key.
        auto cost = [](unsigned step, const Region &z) {
            return (step * 3 * z.stride() + 4095) >> 12; // ceil(48 * step/65536 * bytes/frame)
        };
        unsigned steps[MaxVoices], incoming = 0, playing = 0;
        for (unsigned j = 0; j < needed; j++) {
            const auto &z = *matches[j];
            float pitch = float((int(key) - z.root) * 100 + z.cents) / 1200;
            steps[j] = unsigned(
                std::clamp(float(z.rate) * (65536.0f / 48000) * std::exp2(pitch), 1.0f, 4194304.0f));
            incoming += cost(steps[j], z);
        }
        if (streamKBps)
            for (auto &v : voices)
                if (v.z)
                    playing += cost(v.step, *v.z);
        while (active() + needed > cap || (streamKBps && playing && playing + incoming > streamKBps)) {
            Voice *victim = nullptr;
            for (auto &v : voices)
                if (v.z && (!victim || v.released > victim->released ||
                            (v.released == victim->released && v.id < victim->id)))
                    victim = &v;
            if (!victim)
                return;
            for (auto &v : voices)
                if (v.z && (&v == victim || (whole && victim->id == v.id))) {
                    if (streamKBps)
                        playing -= cost(v.step, *v.z);
                    v.z = nullptr;
                    stats.steals++;
                }
        }
        for (unsigned j = 0; j < needed; j++) {
            const auto &z = *matches[j];
            lastRegion = &z - index.zones;
            Voice *free = nullptr;
            for (auto &v : voices)
                if (!v.z) {
                    free = &v;
                    break;
                }
            if (!free)
                return;
            auto &v = *free;
            v = {};
            v.z = &z;
            v.key = key;
            v.id = k.id;
            v.held = k;
            v.step = steps[j];
            int gain = std::min(32767, int(z.gain) * int(velocity) / 64) >> std::min(headroom, 4u);
            v.left = gain * (127 - std::max(0, int(z.pan))) / 127;
            v.right = gain * (127 + std::min(0, int(z.pan))) / 127;
            v.env.start(z);
            stats.attacks++;
        }
        stats.peakVoices = std::max(stats.peakVoices, active());
    }
    void release(unsigned key, Key event) {
        unsigned id = event.id;
        for (auto &v : voices)
            if (v.z && v.id == id && !(v.z->trigger & 1) && !v.released) {
                v.released = true;
                v.pedal = false;
                v.env.release(*v.z);
                stats.releases++;
            }
        auto program = preset;
        auto current = keys[key];
        keys[key] = event;
        preset = event.owner;
        note(key, event.velocity, true);
        preset = program;
        keys[key] = current;
    }
    void off(unsigned key) {
        if (key >= 128 || !keys[key].down)
            return;
        auto &k = keys[key];
        k.down = false;
        if (!pedal)
            release(key, k);
        else
            for (auto &v : voices)
                if (v.z && v.id == k.id)
                    v.pedal = true;
    }
    void sustain(bool on) {
        pedal = on;
        if (!on)
            for (auto &v : voices)
                if (v.z && v.pedal)
                    release(v.key, v.held);
    }
    // Pick the first missing page that will become audible. A 24-bit stereo
    // page runs out three times as fast as a PCM16 mono page at the same pitch.
    bool request() {
        if (cache.pending)
            return true;
        const auto n = active();
        if (!n)
            return false;
        const auto depth = std::min(lookahead, std::max(1u, (cache.count - cache.pinned - 1) / n));
        const Region *first = nullptr;
        unsigned due = ~0u, next = 0;
        for (auto &v : voices)
            if (v.z) {
                auto &z = *v.z;
                unsigned pos = v.pos, travel = 0;
                for (unsigned ahead = 0; ahead < depth; ahead++) {
                    auto page = cache.find(z, pos);
                    if (page)
                        page->stamp = ++cache.stamp;
                    else {
                        unsigned delay = (travel << 16) / v.step;
                        if (!first || delay < due) {
                            first = &z;
                            due = delay;
                            next = pos;
                        }
                        break;
                    }
                    unsigned limit = page->limit;
                    if (v.looping() && limit >= z.end) {
                        travel += z.end - pos;
                        pos = z.begin;
                    } else {
                        if (limit >= z.frames)
                            break;
                        travel += limit - pos;
                        pos = limit;
                    }
                }
            }
        return first && cache.need(*first, next);
    }
    void render(int16_t *l, int16_t *r) {
        int32_t left[Block]{}, right[Block]{};
        bool starved = false;
        for (auto &v : voices)
            if (v.z) {
                auto &z = *v.z;
                Page *page = cache.find(z, v.pos);
                if (page)
                    page->stamp = ++cache.stamp;
                Page *neighbor = nullptr;
                bool loop = v.looping();
                unsigned end = loop ? z.end : z.frames;
                for (unsigned i = 0; i < Block; i++) {
                    unsigned a = v.pos, b = a + 1;
                    if (b >= end)
                        b = loop ? z.begin : a;
                    if (!page || a >= page->limit || a < page->first) {
                        if (neighbor && neighbor->has(z, a))
                            page = neighbor;
                        else
                            page = cache.find(z, a);
                        if (page)
                            page->stamp = ++cache.stamp;
                        if (!page) {
                            stats.missing += Block - i;
                            starved = true;
                            skip(v, Block - i);
                            break;
                        }
                    }
                    if (b >= page->first && b < page->limit)
                        neighbor = page;
                    else if (!neighbor || !neighbor->has(z, b))
                        neighbor = cache.find(z, b);
                    if (neighbor || !v.frac) {
                        auto x = get(z, *page, a), y = neighbor ? get(z, *neighbor, b) : x;
                        int f = v.frac >> 1;
                        auto mix = [f](int x, int y) { return x + (((y - x) * f) >> 15); };
                        int env = v.env.level >> 15;
                        left[i] += ((mix(x.left, y.left) * env) >> 15) * v.left >> 14;
                        right[i] += ((mix(x.right, y.right) * env) >> 15) * v.right >> 14;
                    } else {
                        starved = true;
                        stats.missing++;
                    }
                    if (!advance(v))
                        break;
                }
            }
        for (unsigned i = 0; i < Block; i++) {
            if (left[i] > 32767 || left[i] < -32768 || right[i] > 32767 || right[i] < -32768)
                stats.clipped++;
            l[i] = int16_t(std::clamp(int(left[i]), -32768, 32767));
            r[i] = int16_t(std::clamp(int(right[i]), -32768, 32767));
        }
        stats.blocks++;
        stats.starved += starved;
    }
    static bool advance(Voice &v) {
        v.frac += v.step;
        v.pos += v.frac >> 16;
        v.frac &= 65535;
        if (v.pos >= v.z->end && v.looping())
            v.pos = v.next(v.pos);
        if (v.pos >= v.z->frames || !v.env.advance(*v.z)) {
            v.z = nullptr;
            return false;
        }
        return true;
    }
    static void skip(Voice &v, unsigned n) {
        while (n-- && advance(v)) {
        }
    }
};
} // namespace samples
