// Optional binding to Audio Buffers R120 Control 12 and Main 2/3.
// Use the pinned r120 directory on the include path. D has no transmitter.
#pragma once
#include "mix.hpp"
#include "control.hpp"
#include <cstring>

namespace r117::lanes {
static_assert(r120::Frames == frames && r120::Hop == hop);
constexpr u8 prepare = 0x71, reply = 0x72, readback = 0x73;
inline r120::Plan transport(const State &s, u32 run, u32 epoch) {
    return {run, s.revision, epoch, {s.boot.id[0], s.boot.id[1], s.boot.id[2]}};
}
template <size_t N>
inline r120::Message pack(r120::Role destination, u8 kind, const u8 (&payload)[N], u32 id, u32 when) {
    r120::Message m{};
    static_assert(N <= sizeof m.payload);
    m.opcode = kind;
    m.bytes = N;
    m.destination = destination;
    m.request = id;
    m.apply = when;
    std::memcpy(m.payload, payload, N);
    return m;
}
inline r120::Message offer(r120::Role destination, const Cue &c) {
    u8 p[wire::cueBytes];
    wire::encode(p, c);
    return pack(destination, prepare, p, c.id, c.when);
}
inline r120::Message answer(const Vote &vote) {
    u8 p[wire::voteBytes];
    wire::encode(p, vote);
    return pack(r120::Role::A, reply, p, vote.id, vote.when);
}
inline r120::Message feedback(r120::Role destination, const State &s) {
    u8 p[wire::stateBytes];
    wire::encode(p, s);
    return pack(destination, readback, p, s.request, s.target);
}
// For diagnostics under an already approved transport plan. A readback is
// never a way to adopt a different expected boot, run, epoch or revision.
inline bool reported(const r120::Input &in, r120::Role local, State &state) {
    r120::Message m{};
    State s{};
    if (!in.raw() || in.raw()->writer() != r120::Role::A ||
        (local != r120::Role::B && local != r120::Role::C) || !r120::getMessage(in, local, m) ||
        m.opcode != readback || !wire::decode(m.payload, m.bytes, s) || s.request != m.request ||
        s.target != m.apply || s.revision != in.raw()->read32(6) || s.boot.id[0] != in.raw()->read32(4) ||
        s.appliedAt > in.number())
        return false;
    state = s;
    return true;
}
inline bool proposal(const r120::Input &in, r120::Role local, Cue &cue) {
    r120::Message m{};
    if (!in.raw() || in.raw()->writer() != r120::Role::A ||
        (local != r120::Role::B && local != r120::Role::C) || !r120::getMessage(in, local, m) ||
        m.opcode != prepare)
        return false;
    Cue c{};
    if (!wire::decode(m.payload, m.bytes, c) || c.when != m.apply || c.id != m.request ||
        c.base != in.raw()->read32(6) || c.boot.id[0] != in.raw()->read32(4) || in.number() >= c.when ||
        validate(c.plan) != Code::ok)
        return false;
    cue = c;
    return true;
}
inline Code receive(Rack &rack, const r120::Input &in, u32 now) {
    r120::Message m{};
    Vote v{};
    if (!in.raw() || !r120::getMessage(in, r120::Role::A, m) || m.opcode != reply ||
        !wire::decode(m.payload, m.bytes, v) || v.id != m.request || v.when != m.apply || in.number() > now)
        return Code::invalid;
    const auto role = in.raw()->writer();
    if (role != r120::Role::B && role != r120::Role::C)
        return Code::invalid;
    return rack.ack(role == r120::Role::B ? B : C, v, now);
}
// Call Gate::allow across *all* streams before consumption. Data in 'out'
// belongs to the caller and must remain live through mix48.
inline Stem read(const r120::Input &in, r120::Stereo &out) {
    if (!in.read(r120::Main, out))
        return {};
    auto &w = *in.raw();
    auto role = w.writer();
    if (role != r120::Role::B && role != r120::Role::C)
        return {};
    return {out.pcm,     role == r120::Role::B ? B : C,
            w.read32(4), w.read32(6),
            w.read32(2), w.number(),
            w.origin(),  w.read32(12)};
}
} // namespace r117::lanes
