// MIT · miniMIDI R119. C++17, R120 v1, no HAL, heap, clocks or global state.
#pragma once
#include "adapter.hpp"
#include "control.hpp"

namespace r119 {
using r120::Frames;
using r120::Hop;
using r120::Role;
using r120::Stereo;
using r120::Work;

static_assert(Frames == 48 && r120::Rate == 48000 && Hop == 3);
static_assert(r120::pin(Role::A) == 4 && r120::pin(Role::B) == 6 && r120::pin(Role::C) == 5);

// Work comes from a sealed A packet. A real valid rest advances envelopes or
// delay, while a hole invalidates continuity. Never run old blocks twice.
struct Position {
    uint32_t next = 0;
    bool valid = false;
    bool accept(const Work &x) const {
        return x.sourceBlock < UINT32_MAX - Hop && x.targetBlock == x.sourceBlock + Hop &&
               (!valid || x.sourceBlock >= next);
    }
    bool advance(uint32_t block) {
        bool gap = valid && block != next;
        next = block + 1;
        valid = true;
        return gap;
    }
};

class Bravo {
    struct Voice {
        uint32_t phase, step, age;
        uint16_t level;
        uint8_t source, channel, key, velocity;
        bool down, held;
    };
    static constexpr unsigned limit = 4;
    Voice voices[limit]{};
    // A supplies monotonically increasing leases, e.g. R96's session per
    // source/cable alias. Pedal applies only within that lease and channel.
    uint32_t session[256]{};
    uint16_t pedal[256]{};
    uint32_t serial = 0, loss = 0;
    Position clock{};

    void quiet() {
        for (auto &v : voices)
            v = {};
        for (auto &p : pedal)
            p = 0;
    }
    void changeSession(uint8_t src, uint32_t token) {
        for (auto &v : voices)
            if (v.source == src)
                v = {};
        session[src] = token;
        pedal[src] = 0;
    }
    static uint32_t octave(uint8_t key) {
        // APC Live's 48 kHz phase increments, one octave higher.
        constexpr uint32_t root[] = {731558,  775059,  821146,  869973,  921705,  976513,
                                     1034588, 1096102, 1161274, 1230329, 1303487, 1381005};
        return root[key % 12] << (key / 12 + 1);
    }
    void handle(const r120::Event &e) {
        const auto src = e.source;
        if (session[src] != e.session) {
            if (e.session < session[src]) {
                ++stale;
                return;
            }
            changeSession(src, e.session);
        }
        const uint8_t channel = e.status & 15, op = e.status & 0xf0;
        const uint16_t mask = uint16_t(1u << channel);
        auto own = [=](const Voice &v) { return v.source == src && v.channel == channel; };
        if (op == 0xb0 && e.a == 64) {
            if (e.b >= 64)
                pedal[src] |= mask;
            else {
                pedal[src] &= ~mask;
                for (auto &v : voices)
                    if (own(v) && !v.down)
                        v.held = false;
            }
        } else if (op == 0xb0 && (e.a == 120 || e.a == 123)) {
            for (auto &v : voices)
                if (own(v)) {
                    if (e.a == 120)
                        v = {};
                    else {
                        v.down = false;
                        v.held = (pedal[src] & mask) != 0;
                    }
                }
        } else if (op == 0x80 || (op == 0x90 && e.b == 0)) {
            for (auto &v : voices)
                if (own(v) && v.key == e.a) {
                    v.down = false;
                    v.held = (pedal[src] & mask) != 0;
                }
        } else if (op == 0x90) {
            // MIDI 127 an octave up exceeds Nyquist. Leave it on A.
            if (e.a == 127) {
                ++aboveBand;
                return;
            }
            Voice *target = &voices[0];
            bool retrigger = false;
            for (auto &v : voices) {
                if (v.velocity && own(v) && v.key == e.a) {
                    target = &v;
                    retrigger = true;
                    break;
                }
                auto rank = [](const Voice &a) { return !a.velocity ? 0 : !a.held ? 1 : !a.down ? 2 : 3; };
                if (rank(v) < rank(*target) ||
                    (rank(v) == rank(*target) && serial - v.age > serial - target->age))
                    target = &v;
            }
            if (target->velocity && !retrigger)
                ++steals;
            *target = {0x40000000u, octave(e.a), ++serial, 0, src, channel, e.a, e.b, true, true};
            ++strikes;
        }
    }
    int16_t sample() {
        int32_t sum = 0;
        for (auto &v : voices)
            if (v.velocity) {
                if (v.held) {
                    if (v.level < 1024)
                        v.level += 8;
                    if (v.level > 1024)
                        v.level = 1024;
                } else if (!v.level || !--v.level) {
                    v = {};
                    continue;
                }
                // R99's parabolic oscillator with a wider intermediate. The
                // peak product is 16384*1024*127 < INT32_MAX. Four voices fit.
                int32_t x = int32_t((v.phase >> 16) & 32767);
                int32_t mag = (x * (32768 - x)) >> 14;
                int32_t gain = mag * v.velocity * v.level >> 19;
                sum += (v.phase >> 31) ? -gain : gain;
                v.phase += v.step;
            }
        return int16_t(sum);
    }

  public:
    static constexpr Role role = Role::B;
    static constexpr unsigned voicesMax = limit;
    uint32_t strikes = 0, steals = 0, stale = 0, aboveBand = 0, losses = 0;
    unsigned active() const {
        unsigned n = 0;
        for (auto &v : voices)
            n += v.velocity != 0;
        return n;
    }
    void reset() {
        quiet();
        for (auto &s : session)
            s = 0;
        clock = {};
        serial = loss = 0;
    }
    bool process48(const Work &x, Stereo &out) {
        out = {};
        if (!x.events || x.notes.count > r120::Batch::Capacity) {
            reset();
            return false;
        }
        if (!clock.accept(x) || (clock.valid && x.notes.loss < loss))
            return false;
        // A sender increments Batch::loss on overflow. A lost release
        // must never leave a sounding gate or sustained pedal.
        const bool gap = clock.advance(x.sourceBlock);
        if (gap || x.notes.loss != loss) {
            quiet();
            ++losses;
        }
        loss = x.notes.loss;
        unsigned next = 0;
        for (unsigned i = 0; i < Frames; i++) {
            while (next < x.notes.count && x.notes.events[next].offset == i)
                handle(x.notes.events[next++]);
            out.pcm[i * 2] = out.pcm[i * 2 + 1] = sample();
        }
        return true;
    }
};

class Charlie {
    // No feedback: a sample contributes twice and expires. Only A owns the
    // return fader. Room changes reset two indices, never clear 72 kB live.
    static constexpr unsigned maximum = 18000;
    int16_t ring[maximum][2]{};
    // A standalone static Endpoint<Charlie> stays entirely in BSS.
    unsigned head = 0, valid = 0, preset = 0;
    Position clock{};
    unsigned past(unsigned frames) const { return head >= frames ? head - frames : head + maximum - frames; }

  public:
    static constexpr Role role = Role::C;
    static constexpr unsigned historyBytes = sizeof(ring);
    unsigned first() const { return preset ? 9000 : 6000; }
    unsigned tail() const { return 2 * first(); }
    void reset() {
        head = valid = 0;
        clock = {};
    }
    bool setRoom(unsigned room) {
        if (room > 1)
            return false;
        if (room != preset) {
            reset();
            preset = room;
        }
        return true;
    }
    bool process48(const Work &x, Stereo &out) {
        if (!x.input) {
            reset();
            out = {};
            return false;
        }
        if (!clock.accept(x)) {
            out = {};
            return false;
        }
        if (clock.advance(x.sourceBlock))
            head = valid = 0;
        const unsigned delay = first();
        for (unsigned i = 0; i < Frames; i++) {
            const unsigned direct = past(delay), cross = past(2 * delay);
            // Read BOTH channels before overwriting the oldest frame.
            for (unsigned ch = 0; ch < 2; ch++) {
                const int same = valid >= delay ? ring[direct][ch] / 2 : 0;
                const int other = valid >= 2 * delay ? ring[cross][1 - ch] / 4 : 0;
                out.pcm[2 * i + ch] = int16_t(same + other);
            }
            ring[head][0] = x.send.pcm[i * 2];
            ring[head][1] = x.send.pcm[i * 2 + 1];
            if (valid < maximum)
                ++valid;
            if (++head == maximum)
                head = 0;
        }
        return true;
    }
};

// Optional integration wrapper. Caller checks Gate::allow across every
// ingress first, begins the future wire once and seals after all clients.
// Don't stamp a pre-change input with a post-change writer generation.
template <class W> struct Endpoint {
    W worker;
    r120::Peer local{};
    uint32_t alphaBoot = 0;
    void reset() {
        local = {};
        alphaBoot = 0;
        worker.reset();
    }
    bool publish(const r120::Plan &plan, uint32_t k, const r120::Input &alpha, r120::Wire &tx) {
        const auto p = plan.peer(W::role);
        if (!p.valid() || alphaBoot != plan.boot[0] || local.boot != p.boot || local.run != p.run ||
            local.revision != p.revision || local.epoch != p.epoch) {
            reset();
            local = p;
            alphaBoot = plan.boot[0];
        }
        const auto *w = alpha.raw();
        if (!p.valid() || !w || w->read32(2) != p.run || w->read32(4) != alphaBoot ||
            w->read32(6) != p.revision || w->read32(12) != p.epoch || tx.writer() != W::role ||
            tx.read32(2) != p.run || tx.read32(4) != p.boot || tx.read32(6) != p.revision ||
            tx.read32(12) != p.epoch || (tx.mask() & r120::Wire::PairMask(r120::Main))) {
            worker.reset();
            return false;
        }
        return r120::process48(worker, r120::work(alpha, k), tx);
    }
};
} // namespace r119
