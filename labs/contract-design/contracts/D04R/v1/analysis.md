# D04R · Evidence and choices · 27 December 2026

**Agreed baseline.** [Native modules](../../../../../firmware/architecture/03-native-modules-and-linking.md), [streaming](../../../../../firmware/architecture/04-storage-and-streaming.md) and [timing](../../../../../firmware/architecture/08-module-execution-and-timing.md) require bounded synchronous responses, caller-paid transitive costs and separate completion latency. Libraries acquire no implicit scheduler slot. Core 1 PB and core 0 services are a baseline placement. Preserve direct shared windows, prepared bindings, five HAL families and the 32-frame timeline.

**Observed.** Checked primary 46802ed228309d2327f138ca766bbc99a7993628 and history c2d6f01b, e67adad3 and 3a51b721. Followed 39 predecessor commits through [handoffs](handoff.json) with git show. Reconciled all unit memberships and capability names in [audit CSV](../../D03/audit/coverage.csv) against [inventory 07](../../../../../firmware/inventory/07-binary-module-plan.md) and [catalogue 03](../../../../../firmware/inventory/03-module-catalogue.md). The CSV describes D03, while this matrix classifies callable roles. Carry forward [D04 research](../../D04/v1/analysis.md) at 485e0c0fcf4e5dc0ccc188689c5f4d724c990eac for R204–284 and earlier investigations, [audit findings](../../D03/audit/analysis.md) for the separation failure, and [D03R decisions](../../D03R/final/DECISIONS.md) for the revised execution model. Source and trace findings below are inspection or pinned prior executions. Only [acceptance](acceptance.md) reports new executions.

**Proposal.** Keep the D04 fixed descriptor pool, ticket discipline and common status prefix. Remove Trim, Gain dependencies, packer, route selector, Clip, Kit, load aliases, hit policy and dedicated export. Original isolation failed on Clip and Kit even for trim. D03R removed concrete processors. Include no application headers and let any C or C++ signature keep its natural call. Bind analytical evidence by function or member pointer outside the call. Retain the queue's small scans and allow trivially copyable records with safe default member initialization. Capacity is available statically for the planner. Absent and late are domain outcomes. A successfully delivered negative lookup differs from a worker failure.

## Evidence matrix

All 57 units and 90 primary capabilities. IDs in the second column use the M prefix. Direct means a bounded synchronous call. Compose means the owner combines calls, possibly with deferred work. Other owners retain their own lifecycle. The last column gives the simplest candidate for the indicated workload.

| Units | M | Observation and limit | Proposed use or exclusion |
|---|---|---|---|
| L01 | 13,21 | R223 binding.c swaps at frame 288000, editor supports compound changes | Direct request and boundary on one prepared index. A single pending choice needs no pool |
| L02 | 27 | R224 values.c validates batches before commit. Revision 4 survives error | Direct scalar get/set, batch validation in owner. No queue per knob |
| L03 | 38 | R240 action.c and golden.csv clamp, reject stale revisions and handle reconnect | Compose applied-state publication. Local tickets cannot deduplicate peers |
| L04 | 31,32 | R262 edit.c future score and undo | Request a prepared revision. Defer reconstruction beyond PB |
| L05 | 71,74 | R263 catalog.c checks ID, generation and serial. trace.csv separates candidate from active | Direct resident lookup or deferred descriptor. Pin the whole generation |
| L06 | 73 | R264 vfs264.c and golden.csv cover failed flush and reverse completion | Queue typed ranges, retire through HAL. No synchronous media wait |
| L07 | 75,76 | R241 import and R230 pcm.c fixed conversion differ in bounds | Direct conversion for fixed dimensions. Parse and allocate offline |
| L08 | 80,82 | R273 interrupted project write | Compose staged save and flush. Preserve previous commit on failure |
| P01–02 | 14–19,35,36 | R225 transforms, R242 timed bursts | Snapshot routes and account for expansion. Processor retains releases |
| P03–04 | 20,22–26 | R226 mix and R227 modulation | Direct coefficient access once per control change. Keep ramps local |
| P05–07 | 28–30,33,34,37 | R228 transport, R243 playback, R244 history | Compose prepared seek and capture. Snapshot extraction separately |
| P08–10 | 50–55 | R229, R245, R246 kernels vary by operators and partials | Inline direct helpers. Multiply invocations by maximum lanes and graph |
| P11–13 | 49,56–59 | R247–249 zone, choke and layered rack | Compose prepared assets. Charge fanout and pin each selected voice |
| P14–16 | 60–64 | R250, R265, R251 tails and history | Direct scales and coefficient reads. External arenas counted separately |
| P17–18 | 65,66 | R230 pack and R231 analysis | Direct bounded block. Snapshot before longer service |
| P19–20 | 68–70 | R252 rejects unknown call closure. R266 rejects five events. R267 mixed native | Admit each reachable import. Reject unsupported window and recursion |
| P21–22 | 78,79,84 | R232 tape and R233 CV | Compose staging and scale lookup. HAL owns physical deadlines |
| P23–24 | 90,77 | R268 peer work and R269 refill need progress | Other owner D03R RR or dedicated service. One submission creates no cadence |
| I01–03 | 39–41 | R256, R257, R220 surfaces | Direct intent or routed MIDI, retain source identity |
| I04–05 | 42,43,47 | R221 feedback and R239 mapping | Read applied state. HAL owns output |
| I06–08 | 44–46 | R258, R259, R222 remote and local UI. R235 physical input held | Compose edits and revisions. No PB display wait |
| I09–11 | 48,72,83 | R260 macro fanout, R272 audition, R261 full command queue | Bound expansion and retry explicitly. D09 owns Lua slicing |
| E01–03 | 01–07 | R205–207, R214–216 and R236 boot, runtime and memory | Other owners supply clock and arenas. Load during maintenance |
| E04–06 | 09–11 | R217 registry, R254 deployment, R237 link | Match generations and remote lead. No pointer tickets on wire |
| E07–09 | 08,12,67,81 | R218 telemetry, R208 math, R255 activation | Bound direct math and drop/count telemetry overflow. Activation separately |
| T01–03 | 85–87 | R212, R213, R234, R253, R270 schema, binding, admission | Tools resolve target ABI, profile and actual call closure |
| T04–05 | 88,89 | R274, R204 and R271 replay | Tools verify linked costs and fixtures. Desktop timing cannot qualify MCU |

## Sources, contradictions and limits

Numbered Firmware packages use their REVISION files in the local research archive and [catalogue](../../../../firmware-rounds/README.md). Rechecked relevant source, traces and results including R208 e559e604, R215 c8a64a4b, R224 bc47de2f, R230 6cad0aa5, R240 f6f72303, R263 d93f4071 and R264 22bc5116. The primary numbered providers carry MIT notices. This revision adapts the project's approved D04 queue directly. No external framework, sample, experiment source or golden asset is embedded.

* [v1 slots](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_DSP.h) and [indexed buffers](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/exec_asm.cpp#L103-L177) informed direct views. Root license unconfirmed at that revision. Keep caller-resolved D01 windows and avoid device clock queries in helpers. See v2 labs/dsp-vm/docs/adr/0004.
* labs/patchbay/src/engine.cpp at 76d3d1df, patchbay ADR 0002 and orchestration ADRs 0003–0005, 0009–0011 distinguish direct control, activation, current cables and stealing. A route edit sends no synthetic releases or replay. Panic and Stop differ. A stolen note's stale off must spare the replacement. Neither route identity nor voice identity is a queue ticket.
* R215 async215.c uses atomic cancellation and retirement. Its golden trace separates worker progress from 64 ready bytes. R238 withheld service for 400 windows. R264's 124 cases include collection after device errors. Keep the serialized D04 pool. A synchronized two-owner transport is extra work and requires evidence in D05. D01 permits one transfer per track. Polling a reply cannot retire that reservation.
* R138 mount reached 7630 microseconds and R279 reported stalls over 39 ms. R269 9f814435 missed even without injected stall under eight deferrals. Discard its 19-turn fixture, compulsory leases and per-cell pumping. A 2 KiB range can use one descriptor and one completion. Bound CPU launch, bus interference and completion publication separately. External completion may be unbounded.
* R214 can defer RR. R261 hooks cannot bound native C. R270 synthetic fits, R275 failed stack pilots and R276–284 finite device, loader and recovery trials leave physical admission open. R284 mixed span 10250 versus idle 2721 in its counters illustrates contention. Never count an instruction sample or an object size as a guaranteed cycle bound.

## Choices and worked-path mapping

A generic invoker would duplicate ordinary calls and complicate arbitrary signatures. A mandatory dispatch table adds lookup and can obstruct inlining. Direct static bindings make relocation a relink decision. A selected shared C entry can still use the platform table. The Bound helper permits either binding and retains no live graph. Function identity, limit units and edge counts appear together in the declaration. Multiplicity and unit checks use wide arithmetic only offline. Include reviewed branches conservatively. Summing mutually exclusive calls is safe but may reject a fit. Use an audited whole-path bound where that matters.

Map the [approved paths](../../D04/final/examples.cpp) to consumer libraries as follows. Signature compilation only in this stage. No new application implementation.

* Parameter read and write belong to one owner. Validate before mutation and snapshot once. Preserve the half gain 16384 case and rejection of 32768. A foreign scalar access can be a direct C import. Batch and concurrent writers need ordering.
* One route request selects a prevalidated alternative, reports busy on overlap and becomes visible on the next boundary before resolving ports. Preserve tails explicitly. No worker required.
* Conversion takes one 32-frame D01 view and a distinct 96-byte packed destination. R230 places signed bits above a zero byte. Charge all 32 writes of three bytes, no per-sample dispatch. R208 rounding differences require target-specific tests.
* Asset identity resolves before narrowing. A missing candidate member prevents whole-program activation. A successful empty hit has separate meaning. Pin PCM through the last reader, transfer and D03R voice. Full pool refuses without altering the existing ticket. Budget scans of N for submit and start, indexed terminal handling and all record copies. Arbitrary completion order and immediate reuse of consumed slots avoid a stalled ring head. Large N may justify an index queue outside this small-pool convention.
* For the wet PB budget charge one boundary, sampler with admitted events and layers, read, gain with its scales and one pack. Charge event construction separately if live. Compute maximum legal call count per plan. Count each synchronous helper once per invocation. Charge later worker steps to their actual owner. Under the D03R service model a caller may dispatch on one turn and collect on another. Reject insufficient service lead even when submission fits.

For Tracks and Rhythm retain prepared, deliberately absent, late and saturated as distinct cases. A missing flip cuts the lane. Pending at cutoff means silence and later drain, never a delayed replay. Busy takes no request. Reject or replan before deadline. Preserve independent Tracks chords, choke, stale releases and timed automation. R187–203 including R200 548fea90 render.js and retrigger.log report 24000 exact frames, five cuts or four when missing. V08 retains 0/3000/7000 repeated at +12000, sustained B, scene 31/32, seeded choices and compensated remote lead. Preserve original bytes and assets and require explicit choice after loss reporting for restricted export. No format tag belongs in the shared call.

## Qualification boundary

A profile binds actual implementation hashes, dependency edges, workload units, caller ownership, clocks, ABI, compiler flags, stack, scratch, regions and bus assumptions. D10/D11 validate these offline. Revalidate on relocation. D06 budgets inclusive jobs, required service, IRQ and margin within 666.67 microseconds at 48 kHz. Require internal SRAM closure on baseline MCU PB. Preserve 16-bit phase and PCM where appropriate. Select fixed M0+, independently evaluated M33 fixed or float, Pi Zero, x86, mobile and browser builds outside the ABI. Bound uses no live arithmetic when evaluated as constexpr. D05 handles hardware, D07 storage, D08 visibility and D09 script safety. No timing, hardware, concurrent access or musical qualification here.

## Primary comparisons · accessed 27 December 2026

* [LV2 Worker 1.18.10](https://raw.githubusercontent.com/lv2/lv2/v1.18.10/include/lv2/worker/worker.h) (ISC) allows scheduled work and later responses with flexible execution context. Keep small requests. Use explicit owner dispatch and collection so admission need not assume a thread or inline worker.
* [libuv 1.50.0 request lifetime](https://raw.githubusercontent.com/libuv/libuv/v1.50.0/docs/src/request.rst) ([MIT](https://raw.githubusercontent.com/libuv/libuv/v1.50.0/LICENSE)) separates cancellation from final callback and storage release. Require quiescence even on failure. No event loop or cancellation callback imported.
* [GCC developer options](https://gcc.gnu.org/onlinedocs/gcc/Developer-Options.html) document callgraph and stack usage output. Use as offline corroboration for the selected build. Those reports cannot establish edge multiplicity, target cycles or physical deadlines. Documentation only.

These are design comparisons. miniMIDI requirements govern all choices.
