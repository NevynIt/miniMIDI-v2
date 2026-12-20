#pragma once
#include "engine.hpp"
#include "recovery.hpp"

namespace rehearsal {
using namespace mm;
using recovery::Cut;
using recovery::Epoch;
using recovery::Grant;
using recovery::Return;
using recovery::Wet;
#include "phrase.hpp"

enum Fault : unsigned { Clean, Slow, Drop, RestartC, RestartB, Stale };
constexpr Board lost(Fault f) {
    return f == RestartB ? B : (f == RestartC || f == Stale) ? C : A; // A means no restart
}

// A private copy of the complete R02 engine lives in each address space.
// No pointers into another instance. The bus can only copy packed Wire images.
struct Peer {
    Node node;
    Wire rx[2], tx;
    CaptureBlock taps;
    Block selected, aligned[DmaSlots];
    Batch applied;
    bool tabs, assigned, dry, late;
    Fault fault;
    unsigned waitUs, blockUs, freeAt, service, lag, rejected;

    void start(Board id, unsigned lead, Fault scenario, bool tabScore, unsigned queue, unsigned block) {
        node.reset(id, lead);
        tabs = tabScore;
        fault = scenario;
        waitUs = queue;
        blockUs = id == A ? block : 0;
    }
    unsigned hop() const { return node.lead + 1; }
    void seal(unsigned t) {
        if (node.role == A) {
            if (tabs) {
                Batch batch;
                for (auto e : tabNotes)
                    if (e.slot == t)
                        batch.append({3, e.status, e.pitch, e.velocity});
                tx = {};
                tx.midi(batch, t);
            }
            if (lost(fault) != A && t == Grant) {
                tx.set(Epoch, 0, fault == Stale ? 1 : 2);
                tx.set(Epoch + 1, 0, lost(fault));
                tx.set(Epoch + 2, 0, Return);
            }
            if (tabs || (lost(fault) != A && t == Grant))
                tx.seal(A, t, node.lead);
        } else if (lost(fault) != A) {
            tx.set(Epoch, 0, assigned ? 2 : 1);
            tx.seal(node.role, t, node.lead, tx.receipt());
        }
    }
    void prime(unsigned k) {
        prepare(node.role, k, node.lead, tx);
        seal(k);
    }

    // One tick is 1/6 us. No wall clock, FIFO prefetch or measured per-job series.
    // Model service with R02 ordinary maxima and its extended-job floor.
    void budget(unsigned k) {
        constexpr unsigned slot = 4000, guard = 3 * (slot / Frames);
        constexpr unsigned ordinary[] = {132, 214, 111};
        constexpr unsigned recoveryJob[] = {111, 192, 83};
        service = (lost(fault) == A ? ordinary : recoveryJob)[node.role];
        if (fault == Slow && node.role == B && k % 120 == 60)
            service = 860;
        const unsigned complete = (k + 1) * slot;
        // Optional what-if on A only. Coincident synthetic memory traffic
        // puts a lower bound on dispatch time, even with no previous backlog.
        const unsigned block = k % 120 == 60 ? blockUs : 0;
        const unsigned begin = std::max(complete + (waitUs + block) * 6, freeAt);
        freeAt = begin + service * 6;
        lag = freeAt - complete;
        late = lag + guard >= node.lead * slot;
    }

    void validate(unsigned k) {
        rejected = 0;
        for (unsigned i = 0; i < 2; ++i) {
            const auto from = Board((node.role + 1 + i) % 3);
            Wire &wire = rx[i];
            if (lost(fault) != A && from != A &&
                wire.get(Epoch, 0) != (from == lost(fault) && k >= Return ? 2 : 1))
                wire = {};
            if (!wire.valid(from, k, node.lead))
                rejected |= 1u << from;
        }
    }

    // k names a completed slot. Return false to leave the old TX ring entry
    // untouched. The two consumers each check that entry against its new stamp.
    bool step(unsigned k) {
        const auto id = node.role;
        const unsigned t = k + hop();
        applied = {};
        late = dry = false;
        service = lag = 0;
        validate(k);
        if (id != A && id == lost(fault) && t >= Cut) {
            const Wire &ctl = rx[id == B ? 1 : 0];
            if (k == Grant && !(rejected & (1u << A)) && ctl.get(Epoch, 0) == 2 &&
                ctl.get(Epoch + 1, 0) == id && ctl.get(Epoch + 2, 0) == Return)
                assigned = true;
            if (!assigned || t < Return)
                return false;
        }
        budget(k);
        if (id == B && !(rejected & (1u << A)))
            rx[1].decode(k, applied);

        node.process(k, rx[0], rx[1], tx, taps);
        seal(t);
        if (id == A) {
            // Independent alignment ring also keeps k-4 alive at lead +3.
            dry = (rejected & (1u << C)) || (lost(fault) == C && k >= Cut && k < Wet);
            for (unsigned j = 0; j < Frames; ++j) {
                aligned[k % DmaSlots][j] = taps[j].dry;
                selected[j] = dry ? aligned[(k - hop()) % DmaSlots][j] : taps[j].wet;
            }
        }
        if (fault == Drop && id == A && t == (tabs ? 1140u : 1490u))
            return false;
        return !late;
    }
};
} // namespace rehearsal
