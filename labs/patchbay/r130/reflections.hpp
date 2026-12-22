// R130 · A private Print monitor for R117/R119 on the fixed R120 lanes.
// C++17, no allocation, no extra delay line. Call only inside the owner's Gate.
#pragma once
#include "alpha.hpp"

namespace r130 {
using r120::Frames;
using r120::Hop;
using r120::Input;
using r120::Role;
using r120::Stereo;
using r120::Wire;

constexpr r117::Plan preset() {
    // Main stays dry. The wet signal is heard only on the separate Print bus.
    return {r117::B | r117::C, r117::straight, r117::A, 0, 127, 0, 0, 0};
}
constexpr int dryLimit = 10240; // D + D/2 + D/4 + four Bravo voices at half < 32768
constexpr bool fits(int v) { return v >= -32768 && v <= 32767; }
constexpr int32_t difference(int16_t l, int16_t r) { return int32_t(r) - int32_t(l); }

// C, after a successful R119 Charlie publication, before the one wire seal.
// Slots 2/3 are untouched. Leave Aux absent on conflict, invalid send or overload.
inline bool attach(const Input &a, Wire &c, bool bypass = false) {
    const auto *w = a.raw();
    if (!w || w->writer() != Role::A || !a.has(r120::Send) || c.writer() != Role::C || c.panic() ||
        c.origin() != a.number() || c.number() != a.number() + Hop || c.read32(2) != w->read32(2) ||
        c.read32(6) != w->read32(6) || c.read32(12) != w->read32(12) ||
        (c.mask() & Wire::PairMask(r120::Aux)) ||
        (c.mask() & Wire::PairMask(r120::Main)) != Wire::PairMask(r120::Main))
        return false;
    Stereo pair;
    for (unsigned i = 0; i < Frames; ++i) {
        const auto dry = int16_t(w->get(i, r120::Send));
        const int right = dry + (bypass ? 0 : int16_t(c.get(i, r120::Main)));
        if (dry != int16_t(w->get(i, r120::Send + 1)) || dry < -dryLimit || dry > dryLimit || !fits(right))
            return false;
        pair.pcm[2 * i] = dry;
        pair.pcm[2 * i + 1] = int16_t(right);
    }
    return c.put(r120::Aux, pair);
}

enum class Mode : uint8_t { Bypass, Echo, Harmony };
enum class Status : uint8_t { Ready, Muted, Unavailable, Slipped, Range };
struct Print {
    Stereo pair{};          // L = dry, R = dry + returns
    int16_t solo[Frames]{}; // R - L, then optional level
};

// A, immediately after alpha.receive for these same validated Inputs. Never
// borrow a previous return. A fault at sample 47 invalidates the whole pair.
inline Status read(const r117::Rack &rack, const r120::Plan &plan, uint32_t k, const Input &b, const Input &c,
                   const r119::Output &out, Mode mode, Print &print, uint8_t level = 127) {
    print = {};
    if (rack.muted() || b.result == r120::Result::Panic || c.result == r120::Result::Panic)
        return Status::Muted;
    const auto &s = rack.read();
    const auto *w = c.raw();
    const bool octave = mode == Mode::Harmony;
    auto valid = [&](const Input &in, uint8_t who) {
        auto slot = r117::index(who);
        const auto *p = in.raw();
        return p && (out.report.heard & s.eligible & who) && in.has(r120::Main) &&
               unsigned(p->writer()) == slot && in.number() == k && k >= Hop && in.origin() == k - Hop &&
               in.origin() >= s.appliedAt && p->read32(4) == s.boot.id[slot] &&
               plan.boot[slot] == s.boot.id[slot] && p->read32(2) == plan.run &&
               p->read32(6) == plan.revision && p->read32(12) == plan.epoch;
    };
    if (!out.dryValid || s.revision != plan.revision || s.boot.id[0] != plan.boot[0] || !c.has(r120::Aux) ||
        !valid(c, r117::C) || (octave && !valid(b, r117::B)))
        return Status::Unavailable;
    if (mode > Mode::Harmony || level > 127)
        return Status::Range;
    for (unsigned i = 0; i < Frames; ++i) {
        unsigned j = i * 2;
        const auto l = int16_t(w->get(i, r120::Aux)), r = int16_t(w->get(i, r120::Aux + 1));
        const int echo = mode == Mode::Bypass ? 0 : out.charlie.pcm[j];
        // Redundant raw return and aligned A copy check payload skew even in
        // a correctly tagged packet. The actual solo comes only from the pair.
        if (l != out.dry.pcm[j] || l != out.dry.pcm[j + 1] || difference(l, r) != echo) {
            print = {};
            return Status::Slipped;
        }
        const int right = int32_t(r) + (octave ? out.bravo.pcm[j] / 2 : 0);
        const int32_t wet = right - int32_t(l);
        const int value = r117::gain(wet, level);
        if (!fits(right) || !fits(value)) {
            print = {};
            return Status::Range;
        }
        print.pair.pcm[j] = l;
        print.pair.pcm[j + 1] = int16_t(right);
        print.solo[i] = int16_t(value);
    }
    return Status::Ready;
}

// A separate stereo mix. Headroom is checked before either signed conversion.
inline bool encode(int16_t backing, int16_t halo, int16_t &left, int16_t &right) {
    const int32_t l = int32_t(backing) + halo, r = int32_t(backing) - halo;
    if (!fits(l) || !fits(r)) {
        left = right = 0;
        return false;
    }
    left = int16_t(l);
    right = int16_t(r);
    return true;
}
constexpr int16_t side(int16_t l, int16_t r) { return int16_t(difference(r, l) / 2); }
constexpr int16_t mono(int16_t l, int16_t r) { return int16_t((int32_t(l) + r) / 2); }
} // namespace r130
