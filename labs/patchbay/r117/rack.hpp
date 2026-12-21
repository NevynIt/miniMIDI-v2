// R117 · Fixed stereo returns and a single future block on Alpha.
// C++17. One control/render owner. Pass complete validated messages between cores.
#pragma once
#include <cstddef>
#include <cstdint>

namespace r117 {
using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
constexpr unsigned frames = 48;
constexpr u8 A = 1, B = 2, C = 4, D = 8, workers = B | C | D;
constexpr u8 straight = 9, cross = 6, splitLeft = 5, leftOnly = 1, rightOnly = 8;
constexpr unsigned index(u8 who) { return who == A ? 0 : who == B ? 1 : who == C ? 2 : who == D ? 3 : 4; }

// One preset on top of existing ports. Mono cables on Print are LL, RL, LR, RR,
// in increasing bit order. Neither a master mute nor a MIDI message is an edit.
struct Plan {
    u8 parts = 0, lr = straight, fxFrom = A, voice = 64, send = 96, wet = 80, answer = 96, room = 0;
};
struct Boots {
    u32 id[4]{};
}; // A, B, C, D. Zero means unavailable.
struct Cue {
    u32 id = 0, base = 0, when = 0;
    Boots boot{};
    Plan plan{};
};
enum class Code : u8 {
    ok,
    waiting,
    ready,
    applied,
    missing,
    late,
    stale,
    reboot,
    invalid,
    feedback,
    cpu,
    ram,
    lanes,
    busy,
    refused,
    conflict,
    unavailable,
    panic
};
inline const char *name(Code c) {
    constexpr const char *names[] = {"ok",    "waiting", "ready",   "applied",  "missing",     "late",
                                     "stale", "reboot",  "invalid", "feedback", "cpu",         "ram",
                                     "lanes", "busy",    "refused", "conflict", "unavailable", "panic"};
    return c <= Code::panic ? names[unsigned(c)] : "invalid";
}
// Trusted admission inputs for the full candidate including existing load,
// transition and transport. Exclude PSRAM. Do not copy estimates from a client.
struct Cost {
    u32 usedBytes, limitBytes;
    u16 worstUs, limitUs;
    u8 pairs, limitPairs;
    constexpr Code check() const {
        if (!limitUs || limitUs > 1000 || !worstUs || worstUs >= 1000 || worstUs > limitUs)
            return Code::cpu;
        if (!limitBytes || !usedBytes || usedBytes > limitBytes)
            return Code::ram;
        return pairs > limitPairs ? Code::lanes : Code::ok;
    }
};
struct Fit {
    Cost board[4];
};
struct Vote {
    u8 who = 0;
    Code decision = Code::invalid;
    u32 alpha = 0, boot = 0, id = 0, base = 0, when = 0;
    u16 tag = 0;
};
struct State {
    Boots boot{};
    Plan live{};
    u32 revision = 1, appliedAt = 0, appliedId = 0;
    u32 request = 0, target = 0;
    u8 eligible = 0, need = 0, got = 0, fault = 0;
    Code result = Code::ok;
    bool pending() const { return result == Code::waiting || result == Code::ready; }
    u8 missing() const { return need & ~got; }
};

inline Code validate(Plan p) {
    if (p.fxFrom & C)
        return Code::feedback; // a return feeding its own input
    if ((p.parts & ~workers) || p.lr > 15 || p.fxFrom != A || p.room > 1 ||
        (p.voice | p.send | p.wet | p.answer) > 127)
        return Code::invalid;
    return Code::ok;
}

// Fixed-length little-endian records, independent of struct padding.
// Version + kind, payload, CRC16 CCITT-FALSE. The token binds the full Cue.
namespace wire {
constexpr size_t cueBytes = 40, voteBytes = 28, stateBytes = 56;
inline u16 crc(const u8 *p, size_t n) {
    u16 c = 0xffff;
    while (n--) {
        c ^= u16(*p++) << 8;
        for (int i = 0; i < 8; i++)
            c = u16((c << 1) ^ ((c & 0x8000) ? 0x1021 : 0));
    }
    return c;
}
inline void put(u8 *p, u32 x) {
    for (unsigned i = 0; i < 4; i++)
        p[i] = u8(x >> (8 * i));
}
inline u32 get(const u8 *p) { return p[0] | u32(p[1]) << 8 | u32(p[2]) << 16 | u32(p[3]) << 24; }
inline u16 shortAt(const u8 *p) { return u16(p[0] | u16(p[1]) << 8); }
inline void pair(u8 *p, u16 t) {
    p[0] = u8(t);
    p[1] = u8(t >> 8);
}
inline void plan(u8 *p, Plan v) {
    p[0] = v.parts;
    p[1] = v.lr;
    p[2] = v.fxFrom;
    p[3] = v.voice;
    p[4] = v.send;
    p[5] = v.wet;
    p[6] = v.answer;
    p[7] = v.room;
}
inline Plan readPlan(const u8 *p) { return {p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7]}; }
inline u16 seal(u8 *p, size_t n, u8 type) {
    p[0] = 1;
    p[1] = type;
    auto c = crc(p, n - 2);
    pair(p + n - 2, c);
    return c;
}
inline bool valid(const u8 *p, size_t n, size_t size, u8 type) {
    return p && n == size && p[0] == 1 && p[1] == type && shortAt(p + n - 2) == crc(p, n - 2);
}
inline u16 encode(u8 (&p)[cueBytes], const Cue &v) {
    put(p + 2, v.id);
    put(p + 6, v.base);
    put(p + 10, v.when);
    for (int i = 0; i < 4; i++)
        put(p + 14 + 4 * i, v.boot.id[i]);
    plan(p + 30, v.plan);
    return seal(p, cueBytes, 1);
}
inline bool decode(const u8 *p, size_t n, Cue &v) {
    if (!valid(p, n, cueBytes, 1))
        return false;
    v.id = get(p + 2);
    v.base = get(p + 6);
    v.when = get(p + 10);
    for (int i = 0; i < 4; i++)
        v.boot.id[i] = get(p + 14 + 4 * i);
    v.plan = readPlan(p + 30);
    return true; // semantic rejection with a reason belongs to stage()
}
inline u16 encode(u8 (&p)[voteBytes], const Vote &v) {
    p[2] = v.who;
    p[3] = u8(v.decision);
    put(p + 4, v.alpha);
    put(p + 8, v.boot);
    put(p + 12, v.id);
    put(p + 16, v.base);
    put(p + 20, v.when);
    pair(p + 24, v.tag);
    return seal(p, voteBytes, 2);
}
inline bool decode(const u8 *p, size_t n, Vote &v) {
    if (!valid(p, n, voteBytes, 2) || index(p[2]) == 4 || p[3] > u8(Code::panic))
        return false;
    v = {p[2], Code(p[3]), get(p + 4), get(p + 8), get(p + 12), get(p + 16), get(p + 20), shortAt(p + 24)};
    return true;
}
inline u16 encode(u8 (&p)[stateBytes], const State &s) {
    for (int i = 0; i < 4; i++)
        put(p + 2 + 4 * i, s.boot.id[i]);
    plan(p + 18, s.live);
    put(p + 26, s.revision);
    put(p + 30, s.appliedAt);
    put(p + 34, s.appliedId);
    put(p + 38, s.request);
    put(p + 42, s.target);
    p[46] = s.eligible;
    p[47] = s.need;
    p[48] = s.got;
    p[49] = s.fault;
    p[50] = u8(s.result);
    p[51] = p[52] = p[53] = 0;
    return seal(p, stateBytes, 3);
}
inline bool decode(const u8 *p, size_t n, State &s) {
    if (!valid(p, n, stateBytes, 3) || p[50] > u8(Code::panic) || p[51] || p[52] || p[53] ||
        validate(readPlan(p + 18)) != Code::ok || (p[46] & ~p[18]) || (p[48] & ~p[47]) ||
        (p[47] | p[49]) > 15)
        return false;
    for (int i = 0; i < 4; i++)
        s.boot.id[i] = get(p + 2 + 4 * i);
    s.live = readPlan(p + 18);
    s.revision = get(p + 26);
    s.appliedAt = get(p + 30);
    s.appliedId = get(p + 34);
    s.request = get(p + 38);
    s.target = get(p + 42);
    s.eligible = p[46];
    s.need = p[47];
    s.got = p[48];
    s.fault = p[49];
    s.result = Code(p[50]);
    return true;
}
} // namespace wire

// Call on the responding worker only after decoding the actual proposal and
// reserving the resources. The observed identity comes from its own boot.
inline Vote respond(const Cue &c, u8 who, u32 ownBoot, Code decision) {
    u8 bytes[wire::cueBytes];
    return {who, decision, c.boot.id[0], ownBoot, c.id, c.base, c.when, wire::encode(bytes, c)};
}

class Rack {
    State s{};
    Cue last{};
    u16 tag = 0;
    bool silenced = false;
    Code finish(Code result, u8 fault = 0) {
        s.fault = fault;
        return s.result = result;
    }
    bool same(const Cue &c) const {
        u8 a[wire::cueBytes], b[wire::cueBytes];
        wire::encode(a, last);
        wire::encode(b, c);
        for (size_t i = 0; i < sizeof a; i++)
            if (a[i] != b[i])
                return false;
        return true;
    }

  public:
    explicit Rack(Boots boot) { s.boot = boot; }
    const State &read() const { return s; }
    // Call before accepting commands, and again with fresh observations at
    // the boundary. A reboot creates a new authority with a dry revision 1.
    void observe(Boots current) {
        if (s.boot.id[0] != current.id[0]) {
            // Seeing a new controller is never a player's Resume gesture.
            const bool keepMuted = silenced;
            *this = Rack(current);
            if (keepMuted)
                panic();
            return;
        }
        u8 changed = 0;
        for (unsigned i = 1; i < 4; i++)
            if (s.boot.id[i] != current.id[i])
                changed |= u8(1u << i);
        s.boot = current;
        s.eligible &= ~changed; // rejoin requires a new committed plan
        if (s.pending() && (changed & s.need))
            finish(Code::reboot, changed & s.need);
    }
    // All four boot fields come from a readback. Only affected boards vote.
    // The local A vote is explicit. Never infer consent from available budget.
    Code stage(const Cue &c, u32 now, const Fit &costs) {
        if (silenced)
            return Code::panic;
        if (!c.id || !c.boot.id[0] || c.boot.id[0] != s.boot.id[0])
            return Code::stale;
        if (c.id == s.request)
            return same(c) ? s.result : Code::conflict;
        if (c.id < s.request)
            return Code::stale;
        if (s.pending())
            return Code::busy;
        last = c;
        s.request = c.id;
        s.target = c.when;
        s.got = 0;
        s.fault = 0;
        s.need = (A | s.eligible | c.plan.parts) & 15;
        if (c.base != s.revision || c.base == UINT32_MAX)
            return finish(Code::stale);
        if (c.when <= now)
            return finish(Code::late);
        Code v = validate(c.plan);
        if (v != Code::ok)
            return finish(v);
        for (unsigned i = 0; i < 4; i++) {
            u8 b = u8(1u << i);
            if (!(s.need & b))
                continue;
            if (!s.boot.id[i])
                return finish(Code::unavailable, b);
            if (s.boot.id[i] != c.boot.id[i])
                return finish(Code::reboot, b);
            v = costs.board[i].check();
            if (v != Code::ok)
                return finish(v, b);
        }
        u8 bytes[wire::cueBytes];
        tag = wire::encode(bytes, c);
        return finish(Code::waiting);
    }
    // 'from' is the trusted ingress, not a byte supplied by the voter.
    Code ack(u8 from, const Vote &v, u32 now) {
        if (!s.pending() || from != v.who || index(from) == 4 || !(s.need & from) || v.id != s.request ||
            v.alpha != s.boot.id[0] || v.boot != s.boot.id[index(from)] || v.base != s.revision ||
            v.when != s.target || v.tag != tag)
            return Code::stale;
        if (now >= s.target)
            return Code::late;
        if (v.decision != Code::ok)
            return finish(Code::refused, from);
        s.got |= from;
        return finish(s.got == s.need ? Code::ready : Code::waiting);
    }
    Code begin(u32 now, Boots liveBoots) {
        observe(liveBoots);
        if (!s.pending() || now < s.target)
            return s.result;
        if (now != s.target)
            return finish(Code::late);
        if (s.got != s.need)
            return finish(Code::missing, s.missing());
        s.live = last.plan;
        s.eligible = s.live.parts;
        s.appliedAt = now;
        s.appliedId = s.request;
        ++s.revision;
        return finish(Code::applied);
    }
    void panic() {
        silenced = true;
        s.eligible = 0;
        finish(Code::panic);
    }
    void resume() {
        if (silenced) {
            silenced = false;
            finish(Code::ok);
        }
    }
    bool muted() const { return silenced; }
};
} // namespace r117
