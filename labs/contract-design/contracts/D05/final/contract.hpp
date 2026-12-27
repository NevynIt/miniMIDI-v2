#pragma once
#include <cstdint>

namespace minimidi::d05 {
// D05 source contract. Bind applicable D01 extent, owner,
// cadence, cutoff and loss policy. Derive PB length and MIDI capacity.
// Replaceable endpoints use stable IDs and fresh sessions shared where
// detach is joint. HAL owns electrical format, pacing, IRQ, PIO,
// DMA, cache work, staging and device completion. No wire ABI here.
// Prepare cores, clocks, pins, buses, channel/IRQ priorities, descriptors,
// addressability, alignment, memory banks and finite work offline. Reject
// conflicts or unproved strict deadlines. MCU PB path in internal SRAM.
//
// Communication: D02 short MIDI windows and separate byte rings unchanged.
// Keep RX/TX progress independent. Bound raw ingress even on invalid data.
// Audio: D01 mono signed PCM16 tracks, 32 frames per block per lane.
// Bind aligned lane groups, completed RX and writable future TX by epoch
// and intended absolute interval. Convert packet sizes/formats in HAL.
// Publish each complete group once. On miss report gap, use declared safe
// fallback (independent silence on output), never relabel stale samples.
//
// Control: per-session ordered batch, prepared capacity, uint32 count and
// contiguous prefix. D01 lifetime. One aligned 32-frame interval per batch,
// offsets 0..31 nondecreasing, ties in report order. Each channel binds
// one kind, unit, calibration and direction. No musical interpretation.
// x: button/gate 0 up or 1 down, signed relative counts or detents,
// absolute axis 0..65535, calibrated CV in signed microvolts. Contacts
// use x,y in 0..65535 with active flag (first active down, then moves,
// inactive up at last position). y otherwise zero. Flags: bit 0 contact
// active, bit 1 clipped, bit 2 synthetic, others zero. Same values for
// supported outputs. HAL applies declared limits and safe idle on loss.
struct Control {
    std::int32_t x, y;
    std::uint16_t channel;
    std::uint8_t offset, flags;
};
static_assert(sizeof(Control) == 12);
// Publish complete batch under D01. Check count <= capacity before access.
// Validate channels, offsets, flags, ranges and room before accepting a
// report. Empty count valid. Preserve edges and deltas. Fold active-low
// wiring in HAL. Absolute axes clip then floor linear scaling from bound
// inclusive limits. Bind contact IDs to channels until release. Reject
// uncalibrated voltage bindings. Keep continuous validity per session.
// Input: one count, normal limit plus reserved tail for every possible
// held release across batches. All readers admit the total. Check whole
// reports against normal room before any state change. On overflow or
// detach close ingress. In the open batch append synthetic releases after
// the accepted prefix at the effective loss offset, after accepted ties,
// in channel order with last contact positions. At or after closure use
// offset zero of the next eligible batch before any new input. Never
// amend published data. Publish once with terminal session status ordered
// after releases. Invalidate continuous state at loss. Keep old-session
// drain ownership through retirement even on shutdown. Bound raw work,
// scans, delivery and drain. Reprime only after cleanup. Reject unbounded
// recovery or insufficient reserved storage.
//
// Output: valid empty holds levels, emits no edges or deltas. Missing at
// cutoff or session loss triggers HAL safe idle independent of input drain.
// Stop grants, suppress revocable edges, account for irrevocable effects
// before final idle. Prevent stale reassertion. Bound queue depth, drain,
// idle and confirmation. Report unreachable if confirmation impossible.
// Reject strict paths lacking edge timing or idle guarantees.
//
// Pixels: bind surface geometry, byte stride, packing, channel order and
// origin offline. Validate row extent and destination bounds without wrap.
// Submit whole surface or bounded tile to its sink.
// Freeze source through retirement. Never silently replace dirty tiles.
// Serialize overlapping sink writes through ordered device effects.
// Never send stride padding. On partial failure report and repaint from
// the current image after quiescence.
// Storage: typed read, write, copy or barrier against prepared resources.
// Validate permissions, byte offsets and lengths without overflow, both
// endpoints, overlap, geometry and lifetime. Direct loads where qualified.
// Exact bytes do not establish typed readiness. For direct PCM prove
// live typed arrays, compatible signed encoding, packing, channel and
// byte order, extent, alignment, visibility and disposable RX at setup.
// Otherwise decode into live typed storage before publishing. Charge
// staging through last read and conversion before demand or reject.
// Separate transfer from persistence. Flash installation outside live PB.
//
// Physical wire deadlines hold independently of PB and RR scheduling.
// Deferred storage and pixel work uses D04 submit/collect exactly. No
// ticket per audio sample, control or MIDI event. Pair deferred identity
// with issuing queue and owner. Pinned unique lifetime may suffice.
// Submit one useful range
// or bounded prepared chain. Return pending on grant, busy or invalid
// without mutation. D04 coupled commit applies. Run DMA autonomously
// where supported. Otherwise admit bounded independent service chunks.
// Collect on later eligible service: pending retains, invalid touches
// nothing. Done/failed retire once after last device and CPU use. Report
// exact extent or explicit uncertainty, reason and effects before reuse.
// Only validated done data may become ready under D01. For exact reads
// short is failed. No blind replay. IRQ alone proves neither safe reuse
// nor wire delivery. Bind the required completion milestone per operation.
//
// Protect coherent ranges including cache lines. Order publication and
// reverse completion per D01. Stage if direct RX is not disposable.
// On cancellation/removal stop grants, suppress obsolete delivery, keep
// a drain owner and isolate ranges through confirmed quiescence. Recover
// failed RX before exposure. Quarantine if retirement cannot be proved.
// Budget CPU submission, bounded IRQ/deferred service and collection,
// device stalls, bus contention, wire lead and first conflicting reuse.
// Never wait or spin in live calls. No fixed latency from queue depth.
} // namespace minimidi::d05
