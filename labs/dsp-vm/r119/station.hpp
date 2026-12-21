// Fixed diagnostic only. Integration supplies an actual approved R117 state,
// boot generations and an explicit Play. No distributed grant is implied.
#pragma once
#include "alpha.hpp"
#if !defined(R120_ROLE) || R120_ROLE == 0
#include "source.hpp"
#endif
namespace r119 {
using r120::Input;
using r120::Wire;

constexpr r117::Boots testBoots{{301, 402, 517, 0}};
constexpr r117::Plan settings(unsigned room = 0, unsigned voice = 64, unsigned wet = 80) {
    r117::Plan p;
    p.parts = r117::B | r117::C;
    p.room = uint8_t(room);
    p.voice = uint8_t(voice);
    p.wet = uint8_t(wet);
    return p;
}
// Test-only admission ceilings. These are inputs to a simulation, never
// measured authority for committing changes on a real rack.
constexpr r117::Fit testFit{{{464 * 1024, 488 * 1024, 750, 750, 2, 2},
                             {112 * 1024, 248 * 1024, 750, 750, 1, 1},
                             {184 * 1024, 248 * 1024, 750, 750, 1, 1},
                             {}}};
inline bool fixedCue(r117::Rack &rack, const r117::Cue &cue) {
    using namespace r117;
    if (rack.stage(cue, cue.when - 1, testFit) != Code::waiting)
        return false;
    for (uint8_t board : {A, B, C})
        rack.ack(board, respond(cue, board, cue.boot.id[index(board)], Code::ok), cue.when - 1);
    return rack.begin(cue.when, cue.boot) == Code::applied;
}

struct Lane {
    uint32_t good = 0, bad = 0, firstBad = UINT32_MAX, actual = 0, digest = 2166136261u;
    r120::Result why = r120::Result::Ok;
    void see(uint32_t k, const Input &input, const Wire *raw) {
        if (input.ok()) {
            ++good;
            digest = (digest ^ raw->read32(46)) * 16777619u;
        } else if (!bad++) {
            firstBad = k;
            actual = raw ? raw->number() : UINT32_MAX;
            why = input.result;
        }
    }
};
template <Role Here> struct Seat;
#if !defined(R120_ROLE) || R120_ROLE == 0
template <> struct Seat<Role::A> {
    Source source;
    Alpha alpha;
    Output output;
    r117::Rack rack{testBoots};
    uint8_t mute = 0;
    uint32_t mixHash = 0, clips = 0;
    void beginSeat(r117::Plan p) {
        source.begin();
        alpha.reset();
        output = {};
        rack = r117::Rack(testBoots);
        fixedCue(rack, {1, 1, 1, testBoots, p});
        mute = 0;
        clips = 0;
        mixHash = 2166136261u;
    }
    void stopSeat() {
        rack.panic();
        alpha.reset();
        output = {};
    }
    bool write(const r120::Plan &plan, uint32_t k, Wire &tx) {
        Stereo dry;
        r120::Batch doubled;
        source.render(k, dry, doubled);
        return alpha.publish(rack.read(), plan, k, dry, doubled, tx);
    }
    bool process(const r120::Plan &plan, uint32_t k, const Input &, const Input &b, const Input &c,
                 Wire &tx) {
        alpha.receive(rack, plan, k, b, c, output, mute);
        clips += output.report.mainClips;
        for (auto v : output.main.pcm)
            mixHash = (mixHash ^ uint16_t(v)) * 16777619u;
        return write(plan, k + Hop, tx);
    }
};
#endif
template <class W> struct Remote {
    Endpoint<W> endpoint;
    void beginSeat(r117::Plan p) {
        endpoint.reset();
        if constexpr (W::role == Role::C)
            endpoint.worker.setRoom(p.room);
        else
            endpoint.worker = Bravo{};
    }
    void stopSeat() { endpoint.reset(); }
    bool process(const r120::Plan &plan, uint32_t k, const Input &a, const Input &, const Input &, Wire &tx) {
        return endpoint.publish(plan, k, a, tx);
    }
};
template <> struct Seat<Role::B> : Remote<Bravo> {};
template <> struct Seat<Role::C> : Remote<Charlie> {};

// Same step method runs in the cross-linked R120 Bus, host rings and WASM.
// 'arm' selects this one pre-agreed diagnostic, with a new run each time.
template <Role Here> struct Station : Seat<Here> {
    // Runtime initialization keeps the delay history out of the flash image.
    Station() {}
    r120::Plan plan{};
    Lane report[3];
    uint32_t rejects = 0;
    r120::Gate gate;
    void begin(uint32_t run, r117::Plan p = settings()) {
        this->beginSeat(p);
        plan = {run, 2, 1, {testBoots.id[0], testBoots.id[1], testBoots.id[2]}};
        gate.panic();
        gate.play(plan);
        for (auto &lane : report)
            lane = {};
        rejects = 0;
    }
    void prime(uint32_t k, Wire &tx) {
        tx.begin(plan.peer(Here), k, gate.muted());
        if constexpr (Here == Role::A)
            if (!gate.muted() && !this->write(plan, k, tx))
                ++rejects;
        tx.seal();
    }
    void step(uint32_t k, const Wire *a, const Wire *b, const Wire *c, Wire *tx) {
        Input ia(a, plan.peer(Role::A), k), ib(b, plan.peer(Role::B), k), ic(c, plan.peer(Role::C), k);
        report[0].see(k, ia, a);
        report[1].see(k, ib, b);
        report[2].see(k, ic, c);
        const bool ok = gate.allow(plan, ia, ib, ic);
        tx->begin(plan.peer(Here), k + Hop, !ok);
        if (!ok)
            this->stopSeat();
        else if (!this->process(plan, k, ia, ib, ic, *tx))
            ++rejects;
        tx->seal();
    }
};
} // namespace r119
