# D07 · First review decisions

All three [handoffs](handoff.json) approved draft ae7a3ed50ec607959cc82c22af24f11f44cc2805. Only comments changed in the header. The [checks](acceptance.md) repeat all three clients and the draft diagnostics. The [57-unit and 90-capability matrix](../v1/analysis.md) still applies.

## Planner

1. Unequal page sizes and overlapping reservations passed. The 14-byte slice fails for three-byte quanta. Its 15-byte replacement wraps at the requested offset. The final three-byte recording stays pending through retirement.
2. Accepted the pointer clarification beside ready() and front(). Logical credit can span arrays. Only Width elements belong to one borrow. Release it before any owner mutation.
3. Keep object alignment, pinned generations and D06 service planning external. Four simultaneous 2 KiB flips need 8192 payload bytes plus old generations and transfer state. Budget the whole burst before the cue.
4. Added the measured five-of-eight priming example to the guide. The weakest refill edge has one quantum. Admission must check reachable thresholds, every wrap phase and finite tails. A nominal capacity check alone would admit a delay the source cannot cover.
5. The second mono page adds 2112 host bytes including 64 bytes of metadata and alignment. Keep one D05 lane per page for direct transfers. Prefer resident D01 data for tiny loops. No new fields or runtime checks.

## Runtime

1. Three-element PCM16 quanta verified partial recording credit, stale rejection, short-read failure and a fresh stopped retry. Failure exposes no partial input.
2. Accepted the stronger expiry wording including close(). The same lifetime rule covers both directions.
3. Keep D05 retirement after worker quiescence. L05–08 own stable identities, validation, synchronization and recovery. A serialized Revision switch gives no durability guarantee.
4. A 40 ms stall plus four guard blocks consumes 64 blocks of slack. With full 2 KiB pages that requires at least three mono or five stereo pages. The replay still shows losses under mixed saves. Admit saves separately. SPI evidence cannot qualify native four-bit wiring or timing.
5. The review's M0+ advance-only objects grew from 98 to 252 text bytes with sink support. The separate acceptance build includes other operations. Sink sealing uses wide arithmetic once per page. Retain one start and finish per transfer with no device dispatch in the sample loop.

## Consumer

1. The independent peak preview handles a full queue by refusing the 513th pair. Interrupted output retains the previous image. A fresh candidate can replace it after validation. No shared change requested.
2. Keep peak extraction, conversion and adapter simulation in consumer support. Their sample policy and workload do not belong in Window.
3. Tracks and Rhythm both require timely scene readiness. Close and drain a missed candidate without replaying its attack. Preserve independent Tracks chords, pinned old voices, choke and stale releases. Repeated flips, frame 31/32 timing and compensated remote lead remain V08 checks.
4. The example's 291000 B/s aggregate excludes overhead. Its 320000 B/s profile and 32-block gap are synthetic. Three concurrent requests need independent capacity or bounded arbitration. The short-loop allowance of 33 blocks depends on at most one short remaining page. Keep those assumptions in the prepared plan.
5. The optional preview costs 1192 host bytes and a 64-sample scan per block. Omitting it removes both. The recorder and stereo source still cost 6376 bytes each. Native and WASM probes agree on those sizes.
