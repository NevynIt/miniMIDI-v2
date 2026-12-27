#pragma once
#include <cstdint>

namespace minimidi::d03 {
// D03 refinement. One C function type for distinct prepared symbols.
// C equivalent: uint32_t name(void *instance). Target C convention.
// Exactly one non-null, correctly aligned context of the symbol's declared
// layout. No opcode, variable frame count, exceptions or implicit ownership.
extern "C" {
    typedef std::uint32_t Entry(void* instance) noexcept;
}

// Package contract, checked offline, never parsed on the sample path:
// Bind role (init, PB, RR or stop), symbol, target ABI and exact context
// layout including sizes, alignments, offsets, pointer targets, extents,
// units, access and initialization. Reject mismatches before activation.
// Same rules for direct and context linking. Stable resources may be
// linked constants. Context holds only required fields, including private
// state inline or by pointer. Share immutable code and tables. No hidden
// mutable globals. One owner core, no concurrent or recursive instance use.
//
// Prepare storage and bindings while stopped. Initialize declared defaults,
// call optional init once. Activate only on success. Failed init must leave
// no outstanding work. Run selected PB and/or RR symbols. To retire, close
// admission, finish calls and drain grants/obligations, then optional stop
// once per initialized instance. Release only after successful retirement.
// Reinitialize before reuse. No live loading or implicit C++ constructors.
//
// Before PB, owner binds a coherent snapshot once. Use D01 typed pointers
// to selected ranges (mono PCM16 = 32 int16_t), const for reads, explicit
// overwrite or accumulate for writes. Bind time if needed (uint64 epoch
// and aligned first frame, fixed rate in Hz), parameters stable for call,
// sample modulation via lanes. MIDI uses D02 Window and its parallel offsets
// where required. No substitute event list on edges. Inputs may be empty.
// Borrow transient views only until return. Cross-call work needs separate
// pinned storage. Respect D01 visibility and retirement, D02 order, coupled
// preflight, output publication, release reservations and recovery.
//
// PB covers one whole 32-frame interval, including nonaudio jobs. RR does
// one bounded step on an eligible turn, preserving continuation in state.
// Never infer elapsed time from RR calls. No waits, allocation or retries
// inside live entries. Synchronous callees inherit caller constraints.
// MCU PB reachable code, helpers, stack, state and accessed data in SRAM.
//
// Return 0 for successful call (including RR progress or idle), 1 for
// refusal before dependent mutation or consumption, 2 for fatal failure.
// Other results fault. The transaction owner publishes only complete,
// due outputs once on group success. For coupled jobs and nested calls
// prove no ordinary refusal can follow first dependent mutation, or keep
// all tentative work private until decision. Reject if neither is proven.
// After mutation unexpected failure faults the group, never return 1 or
// replay input. Isolate affected state and withhold group outputs. Stage
// where earlier contents must survive. Apply D02 recovery at the owner.
// RR success alone does not publish. Declare result readiness and bounded
// completion or cancellation through last use, including on closure.
// On refusal report unavailable, retain only within admitted bounds, use
// declared safe fallback and D02 loss rules. No partial PB success. Fault
// isolates instance and suppresses invalid publications until explicit
// recovery. No rollback of visible writes. Keep unrelated work running.
//
// Declare per linked profile: rate, placement, owner, cadence/deadlines,
// maximum calls, ports, event visits, expansion, assignments, active
// voices including tails, ordered actions, loop trips, output capacities,
// scratch, stack, dependencies and inclusive time with evidence. Count
// failure paths, contention and service gaps. Reject unbounded strict use.
// Derive PB length and MIDI capacity from role and D02 respectively.
// Instrument owns allocation and translates D02 once into ordered private
// actions before their affected samples. Keep equal-frame transitions,
// pair releases with attack identities through steals. Each voice has its
// own state. Declare action producer, total and slice bounds, and last
// reader. Reject missing or short storage. Pin through last use across
// jobs. Call scratch may serve synchronous nested renders only. Refresh
// slices even when empty. Specify how successful render signals completion
// and when slots become reusable. Silence alone cannot free a voice.
// Charge all renders even with one dispatch. No allocator ABI.
} // namespace minimidi::d03
