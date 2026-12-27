#pragma once
#include <cstdint>

namespace minimidi::d01 {
// Source contract for Engine, modules and HAL. No wire or binary layout.
// Prepare once: resolve arena + byte offset to a live, contiguous typed array.
// Reserve in 64-byte units, round up once, satisfy type and device alignment.
// Reject overflow, out-of-bank extents, incompatible aliases, missing access,
// lifetime or timing budget. Baseline MCU PB touches internal SRAM only.
// Static values, scratch and tables use T* (const T* for readers) and a
// prepared element bound. No rotation. Pin storage through last completion.
//
// A track is such an array of N blocks, N a positive power of two.
// One block = 32 frames. Mono PCM16 uses int16_t[N][32]. Other formats
// have their own fixed block extent and empty state (e.g. zero event count).
// One geometry per region. Require compatible layout, count bounds and
// empty semantics. Across all users bound required past and future BEFORE
// masking, including moving heads, interpolation and both ends of spans.
// Floor negative sample offsets to blocks. Require F >= needed future,
// H=N-1-F >= needed past, 0 <= F < N. Replan or reject unproved strict
// needs. Charge rounded storage. Share base and derived mask=N-1.
// Owner initializes empty before priming. Use one coherent job snapshot
// (epoch, binding revision, t=aligned uint64 first frame / 32). Synchronous
// callees borrow it. Musical seek does not change t.
// Address once per contiguous run. Intentional circular taps may alias
// modulo N but cannot prove retention. Schedule aliases as the same cells.
// Split at block boundaries, sample index 0..31.
constexpr std::uint32_t slot(std::uint64_t t, std::int32_t delta,
                             std::uint32_t mask) noexcept {
    return (static_cast<std::uint32_t>(t) +
            static_cast<std::uint32_t>(delta)) & mask;
}

// PB, bounded RR and synchronous calls use ordinary pointers for their
// scheduled access only. Later local reads see earlier stores. Assignment
// replaces, mixing is explicit. No implicit snapshot or per-sample guard.
// One owner advances before opening each new window [t-H,t+F]. For k
// elapsed blocks reset the last min(k,N) labels ending at new_t+F once,
// before publication, never move samples. No reset for k=0. Budget catch-up
// including SRAM clear helpers or fault and re-prime outside PB. At
// startup use empty padding for missing history, never unsigned delivery
// labels. Reject rewind and require t <= (UINT64_MAX >> 5) - F before
// opening, so the final future frame fits. Drain before restarting with
// a fresh epoch. Never relabel a running view.
//
// Async ranges: prove live binding and ownership. Resolve fixed facts
// offline. Check remaining facts before granting and accepting, including
// epoch, full interval, applicable channel and cutoff for timed deliveries.
// Untimed work may use one uniquely outstanding request with pinned storage.
// Never recycle identity while an old completion can arrive. Reject stale,
// duplicate or late results. They may retire only their own pending grant.
//
// Admit lead to first demand AND retirement by first conflict (including
// edits, resets, physical aliases and affected cache lines). Reject unbounded
// strict dependencies. Order conflicting CPU/IRQ accesses by happens-before.
// Publish complete data. Freeze against writes from publication through
// all granted readers' retirement, including pending and declined requests
// until acknowledged. Use e.g. release/acquire ready and reverse completion
// per range. HAL orders device access, barriers, cache work and confirmed
// completion. Time alone cannot establish ownership. On miss report
// unavailable without waiting. Keep busy ranges isolated even on timeout.
// Fault affected flow at any conflict lacking retirement. Never clear busy.
//
// Direct receive requires known destination and exclusive, disposable
// storage. No other access until retired and validated. Publish complete
// valid results only. After failed, partial or late RX, quarantine through
// retirement then restore format-empty before exposure or stop and re-prime.
// This recovery is separate from recycle. Stage if identity is unknown
// or edits must survive rejection. Commit only after validation.
// No transport guarantee, allocator, leases or scheduler in this interface.
} // namespace minimidi::d01
