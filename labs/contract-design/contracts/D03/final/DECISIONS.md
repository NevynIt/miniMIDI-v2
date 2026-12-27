# D03 · Approved decisions

Planner 7a03d59230c28e370438114457bdfb62bc6f7b9f and runtime 39e5aa7f4b1a760992175055bb6d9ea0ba5d7f23 both approved a0183f4760f68c2868654d610ea569b0ec0250c9. No further changes requested. Header and examples remain byte-identical. README updates status, navigation and the profile explanation.

One entry type serves both schedules. No new role, format field or dispatch is needed for either Circuit profile under PLAN e9ee8740. Instrument-private actions preserve lane identity, cut order and polyphony. R200 at 548fea90b6 (labs/usb-descriptors/r200/README.md) supplies a synthetic reference only. V08 owns the new replay.

## First review record

Planner 8d4e8962356234a35e624c665f276aa98cb12d85 and runtime 2db3c1add2663933cdba02aedecd3fc9f53a6dca requested changes to fa174227ac7da36b70aa5e9357bc30284f1bcea3. The draft pins D01 52edc411c59def4a91b763007897953d77e2560d and D02 1a80c02b69613bf41a805a4de5fdd9778e3bf30b. Both headers compared with those commits. All points accepted. [Research](../v1/analysis.md) remains applicable. No architecture change.

## Planner simplification

Keep Entry unchanged, one argument and result, four roles selected by symbol, no universal fields. Resolve ABI and layout per compatible symbol, placement and bindings per instance. Derive PB length and MIDI capacity. Charge actual visits, expansion and RR work separately. The same extent, access, lifetime and workload checks cover every example layout. No runtime selector or duplicate copies of shared code and tables.

## Planner P1 and runtime 3 · Assignment storage and dispatch

One owner partitions a bounded action pool. The README and examples show why three chord actions cannot size a dense block. Reserve 94 transitions, not three equal quotas. Charge 476 bytes of temporary partition storage and 376 bytes of slices. Preserve order with one scatter and no repeated MIDI scans. Explicit jobs require pinned slices through last use. Nested calls can borrow scratch. An empty next slice prevents replay.

The note-only profile proves a maximum of 255 outstanding attacks per key or refuses before overflow. Byte counts cut Manager from 628 to 244 bytes on the checked Arm layouts. Wider workloads need wider private state. This saving excludes scratch. A conservative separate allocation for manager, tentative assignment state, partition and slices costs 256 + 192 + 512 + 384 = 1344 bytes before lanes, tables, stack and MIDI. A batch using stack storage must budget equivalent live space without double counting. Direct homogeneous calls replace the repeated pointer table. Charge assignment and mix dispatch consistently and all surviving calls, checks and binding writes.

## Planner P2 and runtime 1 · Coupled refusal

The transaction owner resolves all recoverable failures before dependent mutation or retains tentative results. Fixed capacity proof avoids per-voice callbacks. The worked example budgets a private assignment copy for dynamic identity exhaustion and keeps existing lanes private until join. A full mixed send refuses before audio. A later unexpected refusal after phase advance faults the group under either schedule. No double consumption or rollback assumption. Charge fallback and any required staging. Reject plans without safe publication.

## Runtime 2 · Completion and reuse

The example reserves step zero for terminal idle, with three boundary checks and no ABI flag. An empty but active slot remains occupied. Reset on every onset and preserve equal-frame release order. Explicit steals retain unmatched FIFO positions. Charge reset and tail work. Other kernels declare their own exact predicate or budget private status.

## Planner P3 · RR completion

The existing meter index supplies readiness once at 32. Success at 16 leaves the result private. Close cancels safely without requiring future turns. Budget retirement and service gaps, freeze separately if necessary. No extra result code or polling.

## Verification and limits

The four README syntax checks passed with GCC 12.2, Clang 14 and Arm GNU 12.2.1 for M0+ and M33. Assertions illustrate layouts and expected outcomes only. Keep all reachable MCU PB work and storage in SRAM. Synchronize at D01 handoffs, never between ordinary sequential renders. Charge descriptors, bus traffic, IRQ and deferred retirement separately. R271 masked measurements cannot price this chain.

V02 replay on Linux/Pi, browser, RP2040 and RP2350 Arm/Hazard3 should compare ordered actions and PCM for both schedules, dense steals, same-frame and repeated notes, late Off, pedal, empty active and finished tails. Inject undersized slices, counter exhaustion, full sends, failure after A and deferred or cancelled meter turns. Require matching results or declared failure without replay, stale publication or premature reuse. Linked calls, helpers, stack, SRAM fit and physical timing remain unqualified.
