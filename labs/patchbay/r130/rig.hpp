// Host-only R123 simulator. All lanes and gains are the actual pinned code.
// The boots, votes, control delivery and wall clock are modeled.
#pragma once
#include "reflections.hpp"
#include "worker.hpp"
#include "ring.hpp"

namespace rehearsal {
using namespace r130;
using r120::Batch;

constexpr uint32_t first = 100;
constexpr r117::Boots original{{301, 402, 517, 0}};
constexpr r117::Fit simulated{{{384 * 1024, 488 * 1024, 700, 750, 2, 2},
                               {112 * 1024, 248 * 1024, 700, 750, 1, 1},
                               {184 * 1024, 248 * 1024, 700, 750, 2, 2},
                               {}}};

// Precompute one agreed future snapshot. Never mark a worker eligible by
// reading its wire. Revoke the old authorization immediately on a reset.
inline bool approve(r117::Rack &r, uint32_t when, bool omitC = false) {
    using namespace r117;
    const auto &s = r.read();
    Cue cue{s.request + 1, s.revision, when, s.boot, preset()};
    if (r.stage(cue, when - 32, simulated) != Code::waiting)
        return false;
    Reservation seats[] = {{A, cue.boot.id[0], cue.boot.id[0]},
                           {B, cue.boot.id[0], cue.boot.id[1]},
                           {C, cue.boot.id[0], cue.boot.id[2]}};
    for (unsigned j = 0; j < (omitC ? 2u : 3u); ++j) {
        auto vote = seats[j].prepare(cue, when - 24, cue.base, simulated.board[j], true);
        Code code = r.ack(uint8_t(1u << j), vote, when - 8);
        if (code != (j == 2 ? Code::ready : Code::waiting))
            return false;
    }
    if (r.begin(when, cue.boot) != Code::applied)
        return false;
    for (auto &seat : seats) {
        Plan p;
        if (seat.resolve(when, r.read(), p) != Code::applied)
            return false;
    }
    return true;
}

enum class Fault { None, Frame, Payload, OldBoot, NoB, Reboot, Panic };
struct Bus {
    r117::Rack rack{original}, next{original};
    r119::Alpha alpha;
    r119::Endpoint<r119::Bravo> bravo;
    r119::Endpoint<r119::Charlie> charlie;
    r120::Gate gate;
    r119::Output mix;
    Print monitor;
    r120::Ring lanes[3];
    Wire rx[3], tx;
    uint32_t k = first, resumeAt = 0, run = 1, epoch = 1;
    Status status = Status::Muted;
    r120::Result received = r120::Result::Missing;

    r120::Plan plan(const r117::Rack &r) const { return r117::lanes::transport(r.read(), run, epoch); }
    void stop() {
        gate.panic();
        alpha.reset();
        bravo.reset();
        charlie.reset();
        rack.panic();
        mix = {};
        monitor = {};
        status = Status::Muted;
        resumeAt = 0;
    }
    bool write(uint32_t n, const Stereo &dry, const Batch &notes) {
        const auto &source = resumeAt && n >= resumeAt ? next : rack;
        auto p = plan(source);
        tx.begin(p.peer(Role::A), n);
        if (!alpha.publish(source.read(), p, n, dry, notes, tx))
            return false;
        tx.seal();
        lanes[0].write(n, tx);
        return true;
    }
    bool begin(uint32_t take) {
        k = first;
        run = take;
        resumeAt = 0;
        rack = r117::Rack(original);
        alpha.reset();
        bravo.reset();
        charlie.reset();
        gate.panic();
        if (!approve(rack, first - 4) || !gate.play(plan(rack)))
            return false;
        for (auto n = first; n < first + Hop; ++n) {
            if (!write(n, {}, {}))
                return false;
            for (unsigned i : {1u, 2u}) {
                tx.begin(plan(rack).peer(Role(i)), n);
                tx.seal();
                lanes[i].write(n, tx);
            }
        }
        // First scored source is first + Hop, heard another Hop later.
        return true;
    }

    bool step(const Stereo &future, const Batch &notes, Mode mode, Fault fault = Fault::None) {
        if (resumeAt && resumeAt == k) {
            rack = next;
            resumeAt = 0;
        }
        for (unsigned i = 0; i < 3; ++i)
            lanes[i].read(k, rx[i]);
        auto &c = rx[2];
        if (fault == Fault::Reboot) {
            auto boot = rack.read().boot;
            ++boot.id[2];
            rack.observe(boot);
            charlie.reset();
            resumeAt = k + 250;
            next = rack;
            if (!approve(next, resumeAt))
                return false;
        } else if (fault == Fault::Frame) {
            // Duplicate one complete frame in place of its successor. Even a
            // resealed packet must fail the independent per-frame counter.
            std::memcpy(c.data + 17 * r120::Words, c.data + 16 * r120::Words, r120::Words * 4);
            c.seal();
        } else if (fault == Fault::Payload) {
            // Legal tags with one wrong payload sample late in the block.
            c.set(47, 9, c.get(47, 9) ^ 1);
            c.seal();
        } else if (fault == Fault::OldBoot) {
            c.put32(4, 0, c.read32(4) - 1);
            c.seal();
        }
        auto p = plan(rack);
        if (fault == Fault::Panic) {
            c.begin(p.peer(Role::C), k, true);
            c.seal();
        }
        const Input a(&rx[0], p.peer(Role::A), k);
        const Input b(fault == Fault::NoB ? nullptr : &rx[1], p.peer(Role::B), k);
        const Input ch(&c, p.peer(Role::C), k);
        received = ch.result;
        if (!gate.allow(p, a, b, ch)) {
            stop();
            return fault == Fault::Panic;
        }
        alpha.receive(rack, p, k, b, ch, mix);
        status = r130::read(rack, p, k, b, ch, mix, mode, monitor);
        if (!a.ok() || mix.report.mainClips || mix.report.printClips)
            return false;
        const auto n = k + Hop;
        tx.begin(p.peer(Role::B), n);
        if (!bravo.publish(p, k, a, tx))
            return false;
        tx.seal();
        lanes[1].write(n, tx);
        tx.begin(p.peer(Role::C), n);
        if (rack.read().eligible & r117::C) {
            if (!charlie.publish(p, k, a, tx) || !attach(a, tx, mode == Mode::Bypass))
                return false;
        }
        tx.seal();
        lanes[2].write(n, tx);
        if (!write(n, future, notes))
            return false;
        ++k;
        return true;
    }
};
} // namespace rehearsal
