# D05 · Approved decisions

Planner 9b96d66f7009405cf62956a905a8c794dd60857f and runtime 7fade7a9cacef2230d85c734023ed8a5c16983eb both approved 9415cceb8a933ab47547b7fe53e781862e72c3ff. Neither requested further changes. Header and examples remain byte-identical. README edits update status and navigation.

The approved design covers typed PCM admission, control recovery across closure, output idle confirmation and ordered overlapping display writes. Five families share ownership rules. Only Control adds a record. Cross-target replay remains separate.

## First review record

Planner a4c71863944091a6059b51eb138ddb0ccc56e107 and runtime f7ac97dcf4c5320993bc67d71389949565e08bc4 requested changes to c99a2367338d7c401af1c5b62eef34b4a1ceac4d. Verified D01 52edc411c59def4a91b763007897953d77e2560d, D04 cbd4b3b67ae3bc0db20ff60829594bb924eb77c0 and transitive D02 1a80c02b69613bf41a805a4de5fdd9778e3bf30b against local headers. All findings accepted within existing architecture. See [draft evidence](../v1/analysis.md).

## Planner simplification and runtime 3 · Identity

Five families, one 12-byte aggregate with five fields and no mandatory functions. Atomic contact coordinates justify y. Derive PB length and MIDI capacity. Bind only applicable facts, sharing session for joint detach. Distinct private ticket types prevent crossing Store and Screen even when values coincide. Validate queue pairing at binding. Each example ticket costs 12 bytes and report eight plus descriptor and completion capacity. Omit explicit identity when a dedicated lifetime proves uniqueness. No runtime provider tag.

## Planner P1 and runtime 2 · Input recovery

One publication and count for normal prefix and reserved tail. Seven physical positions cover five normal plus two simultaneous held releases. The rounded 128 bytes equal two separately rounded buffers without a second pointer. Charge held-state scan across the declared channel bound, report expansion, rejected raw work, all reader visits and terminal notification. Old-session releases follow accepted ties. Loss at closure uses a reserved next batch, even on shutdown. Budget that additional live storage if the prior batch remains frozen. Reject if delivery cannot be bounded. No per-sample loss test.

## Planner P2 · Output idle

Empty holds levels. Miss or loss overrides revocable traffic. Bound all irrevocable edges through final safe idle and confirmation independently of consumer progress. The 31–34 example exposes why an early idle write alone fails. Charge the peripheral owner for cancellation, drain and final write. Report unreachable if confirmation fails. No per-edge ticket.

## Planner P3 and runtime 1 · Typed readiness

The direct example binds 32 live lanes with verified representation, extent, alignment, visibility and disposal. No payload copy on compatible targets. An incompatible target needs staging and 1024 conversions before demand, separately budgeted or rejected. FE FF distinguishes endianness. A short read after 512 bytes exposes no PCM. Restore empty after confirmed retirement or stop. No hot format switch.

## Runtime 3 · Display and inclusive costs

Serialize overlapping sink effects even with separate sources. Keep unsent changes local. After partial failure repaint from current content. Budget eight row transfers or 256 bytes of staging when stride is unavailable. The 3392-byte parent span never determines transmitted payload.

Charge one read submission, a separate busy probe, two observations, identity and result copies, descriptor setup, barriers and recovery. Bound chain length, error and normal IRQ counts, nesting, deferred work, collection gaps, quiescence and bus occupancy. Charge interference once. A 512-beat transfer does not bound IRQ work. Keep PB helpers, stack, working ranges and fallback lanes in SRAM. Apply D01 forward and reverse ordering per coherent range. Budget repeated refill and retirement, audio cutoff, drift, MIDI parsing and releases independently. The R279 stress comparison illustrates insufficient ready lead. R269 turn counts cannot establish bandwidth.

## Checks and replay

README commands passed on GCC 12.2, Clang 14 and Arm GNU 12.2.1 for M0+ and M33. Assertions illustrate layouts and trace expectations only. No driver execution, SRAM fit or timing qualification.

V04/V07 should replay direct and staged signed PCM, removal, stale completion, storage pressure during independent audio/MIDI, display overlap and partial repaint, prior held contacts, simultaneous edges, losses either side of closure and final idle on Linux/Pi, browser/WASM and applicable RP2040 and RP2350 Arm/Hazard3 targets. V08 should compare Tracks and Rhythm cuts, missing versus failed versus late, held B, stale releases, polyphonic chords and typed scene fills across 31/32 with seeded play/skip, automation and choke under local and lead-compensated remote schedules. Preserve unknown bytes and originals on cancelled restricted export. No new profile tag or parser in HAL.
