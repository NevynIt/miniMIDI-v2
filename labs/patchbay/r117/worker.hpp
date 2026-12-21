// Optional one-deep worker admission. Construct once per verified binding.
// Physical buffers stay with the owner. Reserve them before returning OK,
// release them on a failed decision and reset the binding on boot or Panic.
#pragma once
#include "rack.hpp"

namespace r117 {
class Reservation {
    Cue held{};
    u8 who;
    u32 alpha, boot;
    bool pending = false;

  public:
    Reservation(u8 board, u32 alphaGeneration, u32 localGeneration)
        : who(board), alpha(alphaGeneration), boot(localGeneration) {}
    bool waiting() const { return pending; }
    Vote prepare(const Cue &c, u32 now, u32 currentRevision, const Cost &local, bool available) {
        const auto result = [&](Code code) { return respond(c, who, boot, code); };
        if (index(who) == 4 || !alpha || !boot || c.boot.id[0] != alpha || c.boot.id[index(who)] != boot)
            return result(Code::reboot);
        if (!c.id || c.id < held.id || !c.base || c.base == UINT32_MAX || c.base != currentRevision)
            return result(Code::stale);
        if (now >= c.when)
            return result(Code::late);
        if (pending && now >= held.when)
            pending = false;
        if (c.id == held.id) {
            if (!pending)
                return result(Code::stale);
            u8 prior[wire::cueBytes], again[wire::cueBytes];
            wire::encode(prior, held);
            wire::encode(again, c);
            for (unsigned k = 0; k < sizeof prior; k++)
                if (prior[k] != again[k])
                    return result(Code::conflict);
            return result(Code::ok); // no second allocation
        }
        if (pending)
            return result(Code::busy);
        if (!available)
            return result(Code::unavailable);
        Code v = validate(c.plan);
        if (v == Code::ok)
            v = local.check();
        if (v == Code::ok) {
            held = c;
            pending = true;
        }
        return result(v);
    }

    // 'block' labels the source data being processed, not DMA wall time.
    // The control owner must supply the actual approved boundary state. An
    // audio header, a vote or a ready snapshot cannot authorize a switch.
    Code resolve(u32 block, const State &approved, Plan &destination) {
        if (!pending)
            return Code::stale;
        if (block < held.when)
            return Code::waiting;
        pending = false;
        if (block > held.when)
            return Code::late;
        if (approved.boot.id[0] != alpha || approved.boot.id[index(who)] != boot)
            return Code::reboot;
        if (approved.result != Code::applied || approved.appliedId != held.id ||
            approved.request != held.id || approved.target != held.when || approved.eligible != held.plan.parts ||
            approved.appliedAt != block || approved.revision != held.base + 1 ||
            approved.got != approved.need || !(approved.got & who) ||
            (approved.need & (A | held.plan.parts)) != (A | held.plan.parts))
            return Code::refused;
        for (unsigned i = 0; i < 4; i++)
            if ((approved.need & (1u << i)) && approved.boot.id[i] != held.boot.id[i])
                return Code::reboot;
        u8 before[8], after[8];
        wire::plan(before, held.plan);
        wire::plan(after, approved.live);
        for (unsigned k = 0; k < sizeof before; k++)
            if (before[k] != after[k])
                return Code::conflict;
        destination = held.plan;
        return Code::applied;
    }
};
} // namespace r117
