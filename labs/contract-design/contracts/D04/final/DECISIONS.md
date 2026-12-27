# D04 · Approved decisions

Planner 42a217d836e1e248107356650e8dfb924f18236a and runtime 2f6269c8ec976369ab3aaf22556211d2e42cc7c0 both approved 79e7eabf818b7355df3e9bf942fde19e356d337c. Neither requested further changes. The header and examples match the reviewed files byte for byte, including the historical draft comment. README edits update status and navigation.

Both approvals cover the five status values, coupled grant publication, failure information before reuse, observation costs and the distinction between absent and late Circuit slots. There are no new service entries or universal fields. Validation remains separate.

## First review record

Planner c665e82717b580136c2618881da8eadb8922a53d and runtime 1e9a36f5be68f19c82c27085e42a44310f1a60d0 requested changes to 0583fbde3a13b8c92eaf299fa1d6474e680a0f02. Verified draft pins D01 52edc411c59def4a91b763007897953d77e2560d and D03 97419a954cade4b9f8aa5806aba9b61fa43fff51 against the sibling headers. All points accepted. [Research](../v1/analysis.md) remains the evidence baseline. No architecture change.

## Planner simplification and runtime direct costs

Keep five constants, no public fields, aggregates, service calls or required jobs. Busy versus pending distinguishes admission. Invalid versus failed distinguishes retirement. Resolve fixed owner and queue offline. Two catalog tickets now cost 16 rather than 24 bytes before rounding. Keep session for crossing route replies. Dedicated pinned lifetimes need no token. No universal ID or D05 wrapper.

Use direct resident lookup where proved, one scheduled scalar store and one inline snapshot read. Two conversions read 128 bytes and write 256. Fuse widening into a single consumer to avoid intermediate traffic where useful. Share conversion across consumers otherwise. The 328-cycle illustration includes primitive work. Charge linked calls, branches, helpers and nested stack. Keep MCU PB entirely in internal SRAM.

## Planner P1 and runtime 3 · Progress

Admit each queue using work ahead, steps, useful service through publication, collection gates, per-ticket gaps and drain. Seven blocks assumes independent terminal cells. A blocked head can cost ten. Checking just one ticket per three blocks can miss the bound. Budget two checks per observation turn including obsolete requests, eight descriptor bytes for ID and revision per lookup plus identity, status, reserved completion and up to two 12-byte Asset copies. No poll loop. Charge admission and PCM readiness separately.

## Planner P2 and runtime Circuit guidance · Absence

The validated source map alone establishes known empty slots before submission. No new status or profile field. Required-ID failure or busy preserves selection. For Tracks and Rhythm a late range at block 218 offset 24 triggers miss recovery. Only confirmed emptiness deliberately installs silence. Retain the old range through 24 frames and the replacement through its eight remaining frames and subsequent uses. Preserve B, polyphony and stale-release protection. Preparation and export remain outside PB.

## Planner P3 and runtime 1 · Commit and joins

Treat publication of even one required grant as irreversible. Prove exclusive aggregate capacity through final commit or reject. A dedicated lane can use one descriptor and one ready release without copying payload. Atomic external effects need provider support. Reserve private staging and charge commit and worst fault prefix. Retain separately collected results through join and budget reader lifetimes. Cancellation cannot roll back effects. No generic reservation entry.

## Runtime 2 · Failure information

Return typed reason, actual progress and certainty before slot reuse. The example uses two words and an out-of-range unknown sentinel for a 2048-byte write. Charge failure metadata even when no payload is usable. Never blindly replay. Apply D01 failed RX recovery and order cross-core request, terminal and reuse handoffs. Budget descriptor setup, route revision checks and publication, barriers, coherence, DMA occupancy, IRQ and deferred retirement at their owners. Count interference once.

## Checks and replay

README commands passed on GCC 12.2, Clang 14 and Arm GNU 12.2.1. Host arithmetic checked signed fit and exact inverse for all 65536 PCM16 values and R200 block/offset pairs (0,0), (93,24), (218,24), (375,0), (468,24), (593,24). No provider execution or physical qualification.

Replay on Linux/Pi, browser, RP2040 and RP2350 Arm/Hazard3 with saturation, blocked heads, stale revisions, partial and uncertain writes, fault before commit, cancellation racing success, removal and old completion after reuse. Require no escaped grant before success and exactly one retirement afterwards. V08 should compare PC/WASM cuts and PCM for both profiles, missing versus failed versus late, stale releases, 31/32 transition, seeded play/skip, automation and choke across local and lead-compensated remote schedules. Preserve unknown bytes and originals on cancelled export.
