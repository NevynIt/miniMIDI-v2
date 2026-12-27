# D03R design evidence · 27 December 2026

**Proposal.** Keep one job per context. Express entry presence independently of ports and make voice age an optional index over stable slots. Preserve the approved D01 timeline, D02 ordered windows and D03 failure rules. Concrete processors, their tables and their musical decisions move together to consumer support. No change to platform architecture or earlier approvals.

## Evidence base

Primary 5b073889c71df9e470f48587f86c26f248c94918 includes inventory c2d6f01b, HAL e67adad3 and timing 3a51b721. [Native modules](../../../../../firmware/architecture/03-native-modules-and-linking.md) and [execution](../../../../../firmware/architecture/08-module-execution-and-timing.md) govern. Rechecked the [binary plan](../../../../../firmware/inventory/07-binary-module-plan.md) and [catalogue](../../../../../firmware/inventory/03-module-catalogue.md) against the full [unit and capability table](../../D03/audit/coverage.csv) at 358866cc21ad0c46d3907133539fc1e47bf44939. Use that table for individual IDs, ports, bounds, lifetimes and representative source. Its verdicts describe **original D03**. The revision deltas and coverage groups below apply to every capability in the indicated rows.

Followed 30 unique commits through [input handoffs](handoff.json), comparing approved headers, examples, explanations, checks and audit files with git show. Carry forward the [audit](../../D03/audit/analysis.md) and [earlier research](../../D03/v1/analysis.md) at 0b3c2bcbce21f22eaf976d13cffb15686d3ae8d3 for R204–284, earlier failures and Labs overlaps. R numbers refer to the [firmware research packages](../../../../firmware-rounds/README.md) at their REVISION files, including local Firmware sources and evidence.txt. These are inspection and prior observations unless explicitly rerun in [acceptance](acceptance.md). Boot, storage, transport and hardware measurements constrain admission only.

## Coverage and simpler alternatives

24 processing units cover 46 capabilities. Direct means a shape exercised by the revised diagnostics. Composition needs consumer logic or another owner. Historical demonstrations supply parity targets only.

| Units | Evidence and limits | Proposed support and alternative |
|---|---|---|
| P01–02 | R225 transform and approved limiter, generators can fan out or owe releases | Compose D02 input and output or source alone. Bound expansion and reserve releases. A fixed per-voice queue would duplicate work |
| P03–04 | Approved D03 Mixer and Gain, modulation can have zero cables | Compose typed PCM and parameter views. Portless PB direct. No mandatory silent buffer |
| P05–07 | R204 clock, prepared score and capture history need beat interpretation or opening state | Compose transport, page views and external ring. Block alone cannot restore prior notes |
| P08–10 | R229 synth, R245 six operators and R246 variable partials have different costs | Compose shared kernel with private states. Direct slot probes. Count operators, edges and partials separately from voices |
| P11–13 | R248 kit, R249 rack, R200 flips. Directed lanes differ from layered stealing | Compose pinned assets, optional ranks and local ledgers. A single global allocator loses independent groups |
| P14–16 | R265 room uses 238 cells or 15232 bytes. History replay recovered a pulse after 256 blocks | Direct external history, compose taps, filters and detector state. Avoid copying arenas on prepare |
| P17–18 | R267 conversion and audit source and meter | Direct independent source and sink. Compose conversion inline or as a job. Snapshot analysis data before RR |
| P19–20 | R266 vm.c rejects five events and legacy records lose timing. R267 mixes native calls | Direct native mixed probe. Compose a verified bounded backend or reject incompatible input. No silent truncation or arbitrary suspension |
| P21–22 | Overdub and gate edges need longer-lived generations or calibrated deadlines | Compose PCM history and D02 offsets. Storage and HAL own undo persistence and electrical timing |
| P23–24 | R268 serialized room turns and R269 refill, original export failed without process | Direct service-only export now passes. No fake PB or dummy port. Prove service cadence separately |
| I01–05, I09 | R176 and APC/P85 routes combine controls, feedback and transforms | Compose PB edges and RR reports when needed. I/O and gesture policy stay at surface |
| I06–08, I10–11 | R261 console and R272 audition include displays, scripts and upstream requests | Surface owns UI. Compose bounded RR or callable operations. Lua pause/resume remains unqualified |
| L01–04, L05–08 | Route, value, session, score, asset and media libraries have distinct lifetimes | Other owners. Bind prepared views or include bounded calls. No forced scheduled library instance |
| E01–05, E06–09 | R213 linking, R252 closure, R282–284 remote lanes and interference | Engine owns loading, scheduling, exchange and diagnostics. Account for numerical helpers in caller and reserve mandatory service |
| T01–05 | R271 model, R275 stack failures, R277 host hold | Tools build, validate and replay exact profiles. No runtime job for an offline compiler |

The other 33 units account for 44 capabilities. The original D04 trim-only isolation failure remains a separate D04R migration issue. D04 uses Clip and Kit by value or member access. Keep lookup and concrete sample representation together outside generic calls. Leave the old pair intact.

## Contradictions and design choices

* [v1 DSP](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_DSP.h) derives slot from time. Its [assembler](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/exec_asm.cpp) separates attack and release. Keep both actions in order even at one offset. Use D01 absolute blocks and direct windows. No compulsory leases or sample-loop clock division.
* v2 labs/dsp-vm/src/rack.cpp and ADRs 0010, 0015, 0022 and 0026–28 (history 83099f30 and d90c98c5) separate directed ownership, patch order and tails. R249/rack.c prefers oldest attack within tails. R229 and approved D03 prefer earliest release. A stable slot can preserve rank or refresh on release. Scanning dense ranks costs O(N) at transitions and avoids moving kernels or wrapping timestamps. Silence never proves termination. A direct lane needs no ranks.
* The audit failed native background export for both room and refill even though typed service ran. Zero ports cannot distinguish that work from continuity monitoring. A mandatory stub adds a misleading entry. Two independent booleans admit an empty combination. Three compile-time sets replace hasRR. The preprocessor needs one repeated token to emit exact C names. Static assertion prevents drift. No dynamic registry or scheduler branch.
* R16 missed 396 deliveries on a correct 40-voice path. R17 still missed 14 reads with warning. R252's four-event model excludes unbounded paths. R266's four-event ceiling and R269's 19 turns are fixture choices. R284 strict timing remains open. Never extrapolate one fixture to a new workload.

## Uniform admission and costs

**Agreed.** At 48 kHz one block takes 666.67 microseconds. For each exact target and build, bind schemas, select entries, validate aliases and lifetimes, account for shared code and immutable data once and all live state, setup, scratch, stack, windows and external arenas per actual allocation. Require the complete baseline MCU PB closure in SRAM. Per core sum inclusive PB bounds, reserve the largest eligible bounded RR step under the ordinary one-turn rule, mandatory service, IRQ interference, scheduler, transfer and margin. Reject any overrun or missing proof. RR eligibility alone gives no refill guarantee. D06 owns schedule, D10/D11 packaging and admission. No universal byte or cycle figure follows from Work.

**Proposed.** Charge up to 51 times midiIn incoming records and prove simultaneous output capacity per window, including deferred offs and worst expansion. Count each call and bound every loop. Large profiles need checked offline arithmetic. Work is constexpr metadata, with no copy in Job. A single three-voice batch reads one event stream and visits at most 96 voice frames per block. Three independent solo jobs plus two mixers cost five PB calls and 64 additional mix frames in the approved comparison. They can separate routing, state and placement, and clipping order may differ.

For N slots, 2(N+1) bytes on measured targets, constant-time rank and free start, at most N visits each for vacancy, oldest, finish and occupied replacement. Two oldest searches plus vacancy and replacement cost at most 4N visits per attack. Releasing N sustained slots with individual refresh can cost N² visits per pedal lift. Include pending-note tracking and predicate work separately. No universal N, synth ledger or mandatory per-sample manager. Set an affordable bound or specialize the consumer.

Keep 16-bit phase and PCM in constrained kernels, widening for safe products and sums. Block identity is 64-bit once per PB. Select fixed M0+, independently costed M33 fixed or float, Pi Zero and x86 profiles at build time in consumer libraries. Include arithmetic, rate, tables, compiler flags and rounding in profile identity. Approved half-gain results differ by one. Do not silently substitute math or infer Pi performance from host results.

## Worked paths to preserve in consumer libraries

See [approved trace](../../D03/final/README.md) and [source](../../D03/final/examples.cpp). The draft compiles the generic operations only. Independent musical compilation and listening remain consumer work.

| Path | Binding and observable obligation |
|---|---|
| Standalone mono and trio | One prepared table, separate contexts, constexpr pitch helpers outside Job. Compare 32 frames with split solo jobs and mixers |
| Steal, pedal and release | Free then earliest tail then oldest active. Refresh at release. FIFO counts include stolen attacks. Preserve stale off, pedal lift, tail completion and fault on 65536th unmatched strike |
| Transformer and failure | Preserve all 51 offsets and terminal release. Discard rejected MIDI and partial PCM including delayed history |
| Mixer and insert | Exclusive destination or proven last-use input. Check fixed and floating rounding separately |
| Sampler and independent synth | Per-lane replacement, group choke, ordered automation and sustained unrelated voices. Keep asset lifetime through retirement |
| Nonaudio PB and RR | Clock feedback via bounded stream, separate reporting step with idle and capacity handling |

Tracks and Rhythm share this engine. R187–203 including R200 retrigger.log and render.js at 548fea90 report 24000 exact frames, five cuts or four with a missing flip, with independent Tracks sustain. Preserve same-lane cut even on absence, distinguish late and saturated delivery upstream, and keep group choke separate. V08 must replay offsets 0, 3000 and 7000 repeated at +12000, sustained B, stale releases, timed CC, automation and compensated remote delivery. Keep conversion, seeded sequencing, unknown-byte retention and explicit restricted-export loss choices outside the processor. No format switch or device fidelity claim.

## External comparisons

Primary sources consulted 27 December 2026. Concepts only, no third-party code or dependencies.

* [CLAP 1.2.2 plugin.h](https://raw.githubusercontent.com/free-audio/clap/1.2.2/include/clap/plugin.h) separates activation, processing and teardown. Adopt explicit lifetimes. Prepared symbols and 32-frame calls avoid a host extension table and variable block negotiation. [MIT license](https://raw.githubusercontent.com/free-audio/clap/1.2.2/LICENSE).
* [JUCE 8.0.4 Synthesiser](https://raw.githubusercontent.com/juce-framework/JUCE/8.0.4/modules/juce_audio_basics/synthesisers/juce_Synthesiser.h) separates finding a free voice from choosing a victim. Keep the distinction using a bounded predicate and stable indices. Single-owner access avoids locks and virtual dispatch. [Commercial or AGPL terms](https://raw.githubusercontent.com/juce-framework/JUCE/8.0.4/LICENSE.md).
