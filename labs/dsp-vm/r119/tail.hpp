#pragma once
#include "correction.hpp"
#include "flash.hpp"
#include "long_bank.hpp"

namespace r119 {
struct Hit {
    static constexpr unsigned frames = 16800;
    enum Part { Flash, Extra, Restored, Original };
    int16_t mono[4][frames];
    bool render(unsigned id, unsigned velocity, unsigned tune) {
        if (id >= 8 || tune >= 8 || !velocity || velocity > 127)
            return false;
        mmb1::Bank flash{}, longer{};
        if (mmb1::decode(mmb1::embedded, sizeof mmb1::embedded, flash) != mmb1::Error::ok ||
            mmb1::decode(mmb1::longBank, sizeof mmb1::longBank, longer) != mmb1::Error::ok)
            return false;
        r99::Player local, reference;
        local.bind(nullptr, &flash);
        reference.bind(&longer);
        Endpoint<Correction> c;
        c.worker.bind(flash, longer, tune);
        const r120::Plan p{19, 2, 1, {301, 402, 517}};
        constexpr int offset = 47;
        const auto key = uint8_t(36 + id);
        r120::Wire future[Hop + 1];
        for (unsigned k = 0; k < frames / Frames + Hop; k++) {
            if (k < frames / Frames) {
                r120::Wire a;
                a.begin(p.peer(Role::A), k);
                r120::Batch notes;
                if (!k && !notes.append({offset, 2, 1, 3, 0x99, key, uint8_t(velocity)}))
                    return false;
                if (!a.put(r120::Send, {}) || !a.midi(r120::Notes, notes))
                    return false;
                a.seal();
                auto &tx = future[(k + Hop) % (Hop + 1)];
                tx.begin(p.peer(Role::C), k + Hop);
                if (!c.publish(p, k, r120::Input(&a, p.peer(Role::A), k), tx))
                    return false;
                tx.seal();
                for (unsigned i = 0; i < Frames; i++) {
                    const unsigned n = k * Frames + i;
                    if (n == offset && (!local.strike({2, 1}, 0, id, key, velocity, tune) ||
                                        !reference.strike({2, 1}, 0, id, key, velocity, tune)))
                        return false;
                    int first[8]{}, longHit[8]{};
                    local.mix(first);
                    reference.mix(longHit);
                    mono[Flash][n] = int16_t(first[0]);
                    mono[Original][n] = int16_t(longHit[0]);
                }
            }
            if (k < Hop)
                continue;
            const auto peer = p.peer(Role::C);
            r120::Input wet(&future[k % (Hop + 1)], peer, k), lost(nullptr, peer, k);
            Stereo answer, missing;
            if (!wet.read(r120::Main, answer) || wet.origin() != k - Hop || lost.read(r120::Main, missing))
                return false;
            for (unsigned i = 0; i < Frames; i++) {
                const unsigned n = wet.origin() * Frames + i;
                int first = mono[Flash][n], delta = answer.pcm[2 * i];
                if (first + delta != mono[Original][n] || first + missing.pcm[2 * i] != first ||
                    delta != answer.pcm[2 * i + 1])
                    return false;
                mono[Extra][n] = int16_t(delta);
                mono[Restored][n] = int16_t(first + delta);
            }
        }
        return !local.active() && !reference.active();
    }
};
} // namespace r119
