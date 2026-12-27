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
// Owner prepares F in [0,N), history H=N-1-F, initializes all blocks empty
// before priming. Bind mask=N-1. No universal capacity or bank.
// Snapshot epoch, binding revision and absolute t=first_frame/32 once per
// job (aligned uint64 frame clock). Musical seek does not change t.
// For intentional circular access only. Signed deltas alias modulo N.
// Keep independent read/write heads. Normalize sample offsets to a block
// delta and index 0..31, split spans at array boundaries.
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
// or fault and re-prime outside PB. Pre-start history is empty padding.
// Reject rewind or unrepresentable frame ranges. Restart under a fresh
// epoch after draining outstanding users. Never relabel a running view.
//
// For asynchronous access, prepare nonconflicting ranges and sufficient
// lead. Before granting access check live epoch, binding, range/channel,
// full absolute interval and phase/deadline, never just slot parity.
// Finish writes before publishing complete data. Order conflicting CPU
// accesses (including IRQ) by happens-before, e.g. release/acquire ready
// and reverse completion for every reader before overwrite or recycle.
// Time separation alone is insufficient. HAL orders device submission,
// cache maintenance and confirmed completion for the whole affected range.
// No CPU edits during DMA reads, no CPU access during DMA writes.
// Reject stale/duplicate or late deliveries before touching live storage.
// On miss signal unavailable without waiting. Isolate in-flight storage
// until retired even on timeout, stop affected flow if reuse is unsafe.
// No transport guarantee, allocator, leases or scheduler in this interface.
} // namespace minimidi::d01
