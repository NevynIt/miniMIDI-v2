#pragma once
#include <cstdint>

namespace minimidi::d05 {
// D05 source contract. Bind each direction to a typed D01 region, extent,
// owner, cadence, cutoff and loss policy. Stable endpoint + fresh session
// for replaceable devices. HAL owns electrical format, pacing, IRQ, PIO,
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
// Admit peak reports and release work. On overflow or detach report loss
// once via session status, close ingress, invalidate continuous values, release held
// states once in channel order (synthetic, retain contact coordinates).
// Drain accepted prefix first. Reserve recovery capacity independent of
// saturation. No stale edges into a replacement. Reprime before reopening.
//
// Pixels: bind surface geometry, byte stride, packing, channel order and
// origin offline. Validate row extent and destination bounds without wrap.
// Submit whole surface or bounded tile to its sink.
// Freeze source through retirement. Never silently replace dirty tiles.
// On partial output report failure and repaint invalidated area.
// Storage: typed read, write, copy or barrier against prepared resources.
// Validate permissions, byte offsets and lengths without overflow, both
// endpoints, overlap, geometry and lifetime. Direct loads where qualified.
// Separate transfer from persistence. Flash installation outside live PB.
//
// Physical wire deadlines hold independently of PB and RR scheduling.
// Deferred storage and pixel work uses D04 submit/collect exactly. No
// ticket per audio sample, control or MIDI event. Submit one useful range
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
