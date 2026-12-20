#pragma once
#include "wire.hpp"
#include <algorithm>
#include <iterator>

// R37. Logical positions in one 16-channel lane. GP4/5/6 remain distinct
// constant-direction data paths. A logical zero never implies pin release.
namespace lane37 {
using namespace mm;
constexpr unsigned Ring = 8, Hop = DefaultLead + 1, Notice = 12;
constexpr unsigned Cut = 1400, Return = 1632, Stale = 1610;
constexpr unsigned windows[] = {1399, Cut, Stale, Return - Notice, Return, 5554, 5555, 5777};
static_assert(Frames == 32 && Channels == 16 && Slots == 7500 && Hop == 3);
struct Map {
    unsigned epoch, start, end;
    uint32_t owners;
    unsigned owner(unsigned ch) const { return (owners >> (2 * ch)) & 3; }
};
constexpr Map plan(unsigned epoch, unsigned from, unsigned end, unsigned manager, const char *numbers) {
    // 1..6 Switchback MIDI/dry/wet, Afterglow MIDI/dry/automation.
    uint32_t owners = manager | (B << 4) | (C << 6) | (B << 10);
    for (unsigned i = 0; i < 9; ++i)
        owners |= uint32_t(numbers[i] - 'A') << (2 * (7 + i));
    return {epoch, from, end, owners};
}
constexpr Map maps[] = {plan(1, 0, 1024, A, "ABCABCABC"),      plan(2, 1024, Return, B, "AAABBBCCC"),
                        plan(3, Return, 2197, B, "CCCAAABBB"), plan(4, 2197, 4100, C, "BCABCABCA"),
                        plan(5, 4100, 5555, A, "CBACBACBA"),   plan(6, 5555, 5777, B, "BACBACBAC"),
                        plan(7, 5777, 6100, C, "BBBAAACCC"),   plan(8, 6100, Slots, A, "ABCABCABC")};
constexpr bool absent(unsigned k) { return k >= Cut && k < Return; }
constexpr uint16_t number(unsigned k, unsigned f, unsigned ch, unsigned src, unsigned v) {
    // Frame counter, per-position salt, writer and map. The alternating
    // high bits keep a receiver sensitive to a slipped MSB or half-word.
    const uint32_t n = k * Frames + f;
    return uint16_t((n * 40503u) ^ (n >> 16) ^ (ch * 0x129bu) ^ (src * 0x531du) ^ (v * 0x3f1u));
}
inline uint16_t managementCheck(const Wire &w) {
    uint32_t sum = 0x3701;
    for (unsigned i = 0; i < 31; ++i)
        sum = (sum * 33u) ^ w.get(i, 0);
    return uint16_t(sum ^ (sum >> 16));
}
inline void advertise(Wire &w, unsigned k, const Map &m) {
    w.set(0, 0, 0x3701);
    w.set(1, 0, k);
    w.set(2, 0, m.epoch);
    w.set(3, 0, m.end);
    w.put32(4, 0, m.owners);
    // Only the designated manager looks up the next assignment.
    if (k == Stale || (k + Notice == m.end && m.end < Slots)) {
        const auto &g = maps[k == Stale ? 0 : m.epoch];
        w.set(6, 0, g.epoch);
        w.set(7, 0, g.start);
        w.set(8, 0, g.end);
        w.put32(9, 0, g.owners);
    }
    w.set(31, 0, managementCheck(w));
}
enum Mark : unsigned {
    Accepted = 0x80,
    Rejected = 0x100,
    BadSystem = 0x200,
    BadData = 0x400,
    Outside = 0x800,
    BadMidi = 0x1000,
    Expired = 0x2000,
    Late = 0x4000
};
struct Allocation {
    Map active = maps[0], pending{};
    const Map *at(unsigned k) const {
        if (k >= active.start && k < active.end)
            return &active;
        if (k >= pending.start && k < pending.end)
            return &pending;
        return nullptr;
    }
    void advance(unsigned k) {
        if (pending.epoch && pending.start == k) {
            active = pending;
            pending = {};
        }
    }
    unsigned receive(unsigned k, const Wire &w) {
        if (w.get(0, 0) != 0x3701 || w.get(1, 0) != k || w.get(2, 0) != active.epoch ||
            w.get(3, 0) != active.end || w.read32(4, 0) != active.owners ||
            w.get(31, 0) != managementCheck(w))
            return BadSystem;
        Map g{w.get(6, 0), w.get(7, 0), w.get(8, 0), w.read32(9, 0)};
        if (!g.epoch)
            return 0;
        if (pending.epoch || g.epoch != active.epoch + 1 || g.start != active.end || g.start < k + Hop ||
            g.end <= g.start || g.end > Slots || (g.owners & 0x3ffcu) != (active.owners & 0x3ffcu))
            return Rejected;
        unsigned pilots = 0;
        for (unsigned c = 0; c < Channels; c++) {
            if (g.owner(c) > C)
                return Rejected;
            if (c >= 7)
                pilots |= 1u << g.owner(c);
        }
        if (pilots != 7)
            return Rejected;
        pending = g;
        return Accepted;
    }
};

// FNV-style rolling checks over the numerical words, independent of byte
// order. Host reference also compares every individual word and sample.
inline uint32_t mix(uint32_t state, uint32_t word) { return (state ^ word) * 16777619u; }
struct Record {
    uint32_t lane, audio, us;
    uint16_t flags, work, queued, skew;
};
static_assert(sizeof(Record) == 20);
inline void fingerprint(const Wire &w, Record &r) {
    uint32_t h = 2166136261u, pcm = h;
    for (unsigned f = 0; f < Frames; f++) {
        for (auto word : w.data[f])
            h = mix(h, word);
        pcm = mix(mix(pcm, w.data[f][1]), w.get(f, 5));
    }
    r.lane = h;
    r.audio = pcm;
}

struct Change {
    uint16_t slot, values[4];
    Batch midi;
};
inline constexpr Change changes[] = {
#include "changes.inc"
};
struct Node {
    Allocation schedule;
    Synth first, second;
    Block delay[Delay]{};
    unsigned id = 0, cursor = 0, grants = 0, stale = 0, missing = 0, rejected = 0, played = 0, events = 0;
    bool rejoined = false;
    void play(unsigned k, Wire &tx) {
        while (cursor + 1 < std::size(changes) && changes[cursor + 1].slot <= k)
            ++cursor;
        const auto &h = changes[cursor];
        // Reuse R02 channel-one framing before placing the R29 batch at 4.
        tx.midi(k == h.slot ? h.midi : Batch{}, k);
        for (unsigned i = 0; i < Frames; i++) {
            tx.set(i, 4, tx.get(i, 1));
            tx.set(i, 1, 0);
        }
        for (unsigned i = 0; i < 4; i++)
            tx.set(i, 6, h.values[i]);
        tx.midi(mm::schedule(k), k);
    }
    unsigned prepare(unsigned t, const Wire *lane, Wire &tx) {
        tx = {};
        if (t >= Slots)
            return 0;
        const auto *map = schedule.at(t);
        if (!map)
            return Expired;
        if (id == C && t >= Cut && (!rejoined || t < Return))
            return 0;
        if (id == map->owner(0))
            advertise(tx, t, *map);
        for (unsigned c = 7; c < Channels; c++)
            if (map->owner(c) == id)
                for (unsigned f = 0; f < Frames; f++)
                    tx.set(f, c, number(t, f, c, id, map->epoch));
        if (id == A)
            play(t, tx);
        if (!lane)
            return 0;
        const unsigned k = t - Hop;
        Block block;
        if (id == B) {
            Batch a, b;
            Wire midi{};
            for (unsigned i = 0; i < Frames; ++i)
                midi.set(i, 1, lane->get(i, 4));
            if (!lane->decode(k, a) || !midi.decode(k, b))
                return BadMidi;
            played += a.count;
            events += b.count;
            first.apply(k, a);
            first.render(block);
            tx.audio(2, block);
            second.apply(k, b);
            second.render(block);
            const int gain = 96 + lane->get(2, 6);
            for (unsigned f = 0; f < Frames; f++)
                block[f] = mm::pcm(block[f] * gain / 224);
            tx.audio(5, block);
        }
        if (id == C) {
            // R23 clears pre-withdrawal history. Ignore old delay entries
            // until the first freshly recorded sample has made a full turn.
            lane->unpack(2, block);
            Block sum, silence{};
            auto &past = delay[t % Delay];
            echo(block, t >= Return && t < Return + Delay ? silence : past, sum);
            std::memcpy(past, block, sizeof block);
            tx.audio(3, sum);
        }
        return 0;
    }
    // Read all three physical inputs, including the board's own wire.
    // The logical word comes from its single appointed writer. Check every
    // quiet position independently so that two equal sends cannot hide.
    void step(unsigned k, const Wire *const inputs[3], Wire &logical, Wire &tx, Record &r) {
        schedule.advance(k);
        const auto &m = schedule.active;
        unsigned flags = m.epoch;
        unsigned present = 0;
        logical = {};
        for (unsigned c = 0; c < Channels; c++) {
            unsigned s = m.owner(c);
            const auto &own = *inputs[s], &x = *inputs[(s + 1) % 3], &y = *inputs[(s + 2) % 3];
            unsigned other = 0, seen = 0, bad = 0;
            for (unsigned f = 0; f < Frames; f++) {
                const auto v = own.get(f, c);
                logical.set(f, c, v);
                other |= x.get(f, c) | y.get(f, c);
                seen |= v;
                if (c >= 7)
                    bad |= v ^ number(k, f, c, s, m.epoch);
            }
            if (other)
                flags |= Outside;
            if (c >= 7 && seen) {
                present |= 1u << s;
                if (bad)
                    flags |= BadData;
            } else if (c >= 7 && !(s == C && absent(k)))
                flags |= BadData;
            if (s == C && absent(k) && seen)
                flags |= BadData;
        }
        if (!(present & (1u << C)))
            ++missing;
        flags |= present << 4;
        if (present != (absent(k) ? 3u : 7u))
            flags |= BadData;
        const unsigned action = schedule.receive(k, logical);
        if (action == Accepted) {
            ++grants;
            if (schedule.pending.start == Return)
                rejoined = true;
        }
        stale += action == Rejected;
        flags |= action;
        fingerprint(logical, r);
        flags |= prepare(k + Hop, &logical, tx);
        rejected += bool(flags & 0xfe00);
        r.flags = uint16_t(flags);
    }
};
} // namespace lane37
