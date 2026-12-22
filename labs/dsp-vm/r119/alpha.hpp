// MIT · miniMIDI R119. R117 owns permissions, gains and the final stem sum.
// This adapter owns the local delay and prepares the *undelayed* FX send.
#pragma once
#include "lanes.hpp"
#include "workers.hpp"

namespace r119 {
struct Output {
    Stereo dry{}, bravo{}, charlie{}, main{}, print{};
    r117::Mix report{};
    bool dryValid = false;
};

class Alpha {
    // At poll(k), A reads the return for k-3 and prepares k+3. Keep the
    // locally rendered samples even if A's own receive lane is missing.
    struct Slot {
        Stereo audio;
        uint32_t run, boot, epoch, number;
    };
    static constexpr unsigned depth = 8;
    static_assert(depth > Hop * 2);
    Slot saved[depth]{};
    Stereo unused{};

  public:
    void reset() {
        for (auto &slot : saved)
            slot.run = 0;
    }
    // Call before seal(). The owner supplies the R117 state selected for
    // this source boundary. Use an empty, valid Batch in every quiet block.
    bool publish(const r117::State &state, const r120::Plan &plan, uint32_t k, const Stereo &local,
                 const r120::Batch &doubled, r120::Wire &tx) {
        constexpr unsigned fields =
            r120::Wire::PairMask(r120::Main) | r120::Wire::PairMask(r120::Send) | 1u << r120::Notes;
        if (!plan.peer(Role::A).valid() || plan.boot[0] != state.boot.id[0] || (tx.mask() & fields) ||
            tx.writer() != Role::A || tx.number() != k || tx.origin() != k || tx.panic() ||
            tx.read32(2) != plan.run || tx.read32(4) != plan.boot[0] || tx.read32(6) != state.revision ||
            state.revision != plan.revision || tx.read32(12) != plan.epoch)
            return false;
        saved[k % depth] = {local, plan.run, plan.boot[0], plan.epoch, k};
        Stereo send{};
        if (state.eligible & r117::C)
            for (unsigned i = 0; i < Frames * 2; i++)
                send.pcm[i] = int16_t(r117::gain(local.pcm[i], state.live.send));
        return tx.put(r120::Main, local) && tx.put(r120::Send, send) &&
               tx.midi(r120::Notes, (state.eligible & r117::B) ? doubled : r120::Batch{});
    }

    // Invoke after Gate::allow across the complete snapshot. B and C are
    // checked against the approved plan, never the incoming wire headers.
    // read() exposes raw stems. The returned Main already has R117 gains.
    void receive(const r117::Rack &rack, const r120::Plan &plan, uint32_t k, const r120::Input &b,
                 const r120::Input &c, Output &out, uint8_t mute = 0, const r117::Stem &delta = {}) {
        if (rack.muted() || b.result == r120::Result::Panic || c.result == r120::Result::Panic) {
            reset();
            out = {};
            return;
        }
        auto &slot = saved[(k - Hop) % depth];
        out.dryValid = k >= Hop && slot.run && slot.run == plan.run && slot.boot == plan.boot[0] &&
                       slot.epoch == plan.epoch && slot.number == k - Hop;
        out.dry = out.dryValid ? slot.audio : Stereo{};
        const r117::Time t{plan.run, k, plan.epoch};
        auto bs = r117::lanes::read(b, out.bravo), cs = r117::lanes::read(c, out.charlie);
        if (!r117::accept(rack.read(), t, bs, r117::B))
            out.bravo = {};
        if (!r117::accept(rack.read(), t, cs, r117::C))
            out.charlie = {};
        if (mute & r117::B)
            bs = {};
        if (mute & r117::C)
            cs = {};
        out.report =
            r117::mix48(rack, t, out.dry.pcm, bs, cs, delta, out.main.pcm, out.print.pcm, unused.pcm);
    }
};
} // namespace r119
