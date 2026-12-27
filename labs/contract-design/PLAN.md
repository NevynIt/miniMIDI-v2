# Contract design and validation plan

**Required for every stage** — [Usable C++ API and executable acceptance tests](USABILITY.md). This governs design and review.

[Coordinator entry](README.md) · [Workflow and roles](WORKFLOW.md) · [Machine-readable stage graph](rounds.json)

## Circuit compatibility

Circuit Tracks and Circuit Rhythm are alternative file formats and functional profiles of one miniMIDI engine. miniMIDI decisions take precedence over external implementations and inferred device behavior. Keep the unrestricted profile intact. Parse, convert, resolve assets and prepare bounded work outside real-time processing. Preserve original bytes, assets and unknown fields. Before restricted export report unsupported, approximated and discarded features and require an explicit choice before writing a separate copy.

### Required scenarios

Use R187–R203 as evidence. D01 covers pinned sample lifetime through replacement. D02 covers ordered microtiming across blocks, scene and pattern chains and seeded probability. D03 covers sample flips, retriggering, stale releases, choke groups and automation with independent polyphonic synths. D04 distinguishes prepared hits, deliberate absence, late delivery and saturation. Preserve the existing V08 replay.

### Remaining design evidence

D05–D07 check readiness, lead time, burst limits and storage lifetime across scene changes. D08–D09 check edit visibility and automation without depending on scripts for deadlines. D10–D11 check shared packaging, profile constraints, opaque retention and pre-save loss reports. D12 checks ordered remote delivery and lead across boundaries. Reuse existing facilities throughout. No additional runtime tags, modules or contracts are justified by a format name.

**Current campaign design — 27 December 2026.** The 81 research rounds R204–R284 are evidence and reusable source, not a frozen production interface. This plan has 12 strictly ordered contracts, two independent three-seat checks per revised design, then eight experimental validation rounds. All design work is offline. No production firmware or physical bench work is authorized by this document.

The design IDs D01–D12 and V01–V08 are stable. The `register.py` importer allocates collision-free R IDs from the actual shared plan. A stage is not a finished contract merely because it has a report. See the [review gates](WORKFLOW.md#handoffs-and-gates).

## Contract goals

For every contract, simplicity and low runtime overhead are acceptance criteria, not optional nice-to-haves. Preserve miniMIDI's agreed architecture and musical behavior. Use existing results to understand cases and trade-offs, never to silently turn a temporary prototype choice into a requirement. The first Architect pass researches actual relevant use cases, implementation evidence and external inspiration; the following briefs identify important starting points, not an exhaustive research boundary.

## D01 · Shared Memory & Circular Buffers

**Goal:** One simple memory model for audio, MIDI, values, scratch and static tables; fixed addresses, absolute block clock, local and cross-core access.

**Technical inputs:** None; this is the starting foundation. 

**Design questions and constraints.** Define the minimum arena/track and pointer-view contract; preserve writable history/current/future, moving read/write positions and independent readers. Fixed physical cells, clear the newly recycled future block only. Same-core cooperative order is the protection: do not mandate acquire/release leases, lock, copy or atomic operations on ordinary local sample access. For cross-core/DMA handoffs specify only necessary ownership, lead, publication and reuse rules. Permit deliberate overwrites and explicit accumulation; avoid C++ data races.

**Required worked examples.** Use an eight-slot ring and two readers; show a future click becoming current, deliberate history edit, a DMA reader in flight, a stale publication, and a wrap. Distinguish sample visibility from guaranteed transport timing.

**Starting evidence.** R204, R206, R207, R219, R223, R237, R275, R278, R280; v1 slot arithmetic; original v2 track and cooperative playback ADRs.

**Scope limit.** Provide working typed track views and operations for the D01 executable scenario. Exclude general allocators and lock managers. Ring sizes and bank placement are planner choices.

## D02 · MIDI Events & Communication Streams

**Goal:** One ordered MIDI representation and common window capacity, plus distinct bidirectional generic byte streams; uniform modules and simple planner.

**Technical inputs:** D01 The previous contract's final approval is also a mandatory sequencing gate.

**Design questions and constraints.** Derive the standard record, count/capacity and buffer layout from actual message types and 64-byte allocation units; decide one canonical window format and default capacity rather than carrying 4/8/16/32-event lab variants. Preserve order and raw short messages, no mandatory timestamp per HAL MIDI message; distinguish internal musical timing and optional local scheduling metadata. Specify routing/fanout/merge and overflow policy without blind loss of releases. Separate serial/CDC/UART bytes and any long-message fragmentation from MIDI; use stable endpoint identity and independent RX/TX cursors. No conversion per sample.

**Required worked examples.** One 10-note chord, note-off/retrigger, sequencer burst, merge of two ports, serial command/reply, device detach. Show fixed workload bounds and what happens at full capacity.

**Starting evidence.** R204, R209, R225, R233, R242–R244, R256–R257; v2 MIDI track ADR 0007.

**Scope limit.** No full MIDI parser/driver. Avoid arbitrary format negotiation; justify any genuinely distinct encoding or exception. Do not equate MIDI events with voices.

## D03 · Processing ABI, Instances & Voices

**Goal:** A small shared native job/entry interface and uniform per-instance state; monophonic voice kernel as the basic synth building block.

**Technical inputs:** D01, D02 The previous contract's final approval is also a mandatory sequencing gate.

**Design questions and constraints.** Define common 32-frame PB entry, bounded RR entry, lifecycle, context and typed input/output windows; separate code, immutable shared tables, per-instance mutable state and parameter views. Evaluate one code instance executing N voice contexts with a voice manager or explicit job list; multiple voices pay their own execution/state cost, not code duplication. Voice allocation is separate from oscillator/envelope/filter work. Use D02 windows consistently; translate musical events to per-voice actions at the appropriate owner, not arbitrary event limits in every voice. Keep MIDI-only, audio-only and mixed modules on one contract.

**Required worked examples.** Standalone one voice, three voices using one code/table, voice steal/release, MIDI transformer, mixer, sampler, effect and nonaudio PB. Show state layout and call costs, compare batch vs individual dispatch without choosing a universal voice count.

**Starting evidence.** R208, R213, R225–R233, R245–R251, R265–R267, R249 rack; native architecture chapters 03/08.

**Scope limit.** No DSP implementation or general plugin runtime. Do not bake lab-specific voice counts into the ABI. Establish fixed workload/profile declarations and lightweight source C++ with stable C-callable native boundary.

## D04 · Callable Libraries

**Goal:** The same simple calling conventions for bounded synchronous functions and operations that complete later.

**Technical inputs:** D01, D03 The previous contract's final approval is also a mandatory sequencing gate.

**Design questions and constraints.** Define caller-paid inclusive timing, fixed or declared workload limits, context/state ownership, return conventions and minimal request/result semantics. Prefer direct calls or inlining where possible; optional shared native providers must not impose scheduler slots or a universal dispatch table. Large work starts asynchronously and returns quickly; separate completion latency from response latency. Coordinate with D05 without duplicating request interfaces. Do not require callbacks, locks, heap or polling in the PB inner path.

**Required worked examples.** A parameter get/set, a bounded PCM conversion, a route request, an asset lookup and a full asynchronous queue; show transitive caller budget and how a result becomes visible.

**Starting evidence.** R208, R215, R224, R230, R240, R263, R264; architecture 03/08.

**Scope limit.** No common service framework merely for symmetry. Reject unbounded calls on a live hard-real-time path; explain what belongs to maintenance.

### D03 coverage audit before D03R

The Architect should use the [module inventory](../../firmware/inventory/07-binary-module-plan.md) to check D03 against each of the 24 processing units and all 46 capabilities. Include processing roles found in the other 33 units or newer Labs. Account for exclusions. Record a searchable crosswalk in R470 analysis and carry it into the published explanation. For each unit identify its ports, state and lifetime, block work, background work, bounds, representative source and verdict. Distinguish direct support, composition, another contract’s responsibility and demonstrated gaps. Separate tested cases from inspection.

Reuse existing clients. Run small C++ consumers against approved D03 for uncovered processing shapes, especially sources, sinks, mixed MIDI/audio, large external history and background-only work. Check native, VM and Lua boundaries without assuming a working backend. Keep synth support. Prefer shared patterns over module specializations. Escalate only concrete missing operations with a failing use case, smallest shared fix and cost. Preserve original D03. D03R is the authorized separate revision.

## D05 · HAL, DMA & Asynchronous Operations

**Goal:** The five device-facing contracts with efficient block/descriptor exchange and minimal CPU involvement.

**Technical inputs:** D01, D04 The previous contract's final approval is also a mandatory sequencing gate.

**Design questions and constraints.** Retain Communication Streams, Audio I/O, Control I/O, Pixel Output and Storage I/O. HAL owns physical devices, DMA/PIO, IRQ, staging and completion. Describe one submission/completion model only where needed; bounded submit/poll and batch/range transfers, ownership and publication. DMA should transfer a whole useful range autonomously where supported, not one RR invocation per 64-byte cell. Distinguish external device latency, CPU service work and wire deadlines; pin core and hardware resources offline. Do not force all devices into a single byte-copy loop or generic class hierarchy.

**Required worked examples.** Start a 2 KiB transfer, return immediately, HAL/DMA runs while PB continues, completion publishes a ready range. Include a bounded BUSY/error or removal example, independent audio/MIDI, display update and normalized controls.

**Starting evidence.** R209–R211, R215, R219, R238, R269, R275–R280; HAL families inventory 06.

**Scope limit.** No actual drivers, register maps or new hardware wiring. Use direct memory when appropriate, not universal request objects. Do not infer bandwidth from the simulated R269 step count.

## D06 · Scheduler, Core Allocation & Timing

**Goal:** A cooperative scheduler with configurable core allocations and a verifiable deadline budget, without runtime bloat.

**Technical inputs:** D03, D04, D05 The previous contract's final approval is also a mandatory sequencing gate.

**Design questions and constraints.** PB runs all admitted jobs per 32-frame block; one bounded RR job step per core is the simple baseline. Returning PB overrun defers RR without stealing mandatory PB/HAL deadlines; a true missed deadline is a fault. Define minimal instrumentation outside inner loops, no scheduler-side work stealing. Give required HAL services actual cadence, capacity and bus/IRQ budgets; efficient asynchronous transfer may remove any need for extra scheduling classes. Default Core 0 HAL/services, Core 1 PB plus available RR; profiles may differ. Include inclusive callable bounds, SRAM-only PB closure, physical bank/priority planning (addresses selected offline), DMA and IRQ interference. Keep Lua-specific preemption to D09.

**Required worked examples.** Two core schedule at actual sample rate and clock, nominal tick, returning overrun, lost RR service deadline, truly late/nonreturning job, concurrent DMA on different banks. Distinguish reserve from spare bandwidth.

**Starting evidence.** R206, R214, R252, R270, R271, R275, R276, R282, R284; architecture 08.

**Scope limit.** No full scheduler or RTOS. A measured maximum or instruction count is not WCET; do not make unsupported guarantees or treat per-module experimental margins as universal.

## D07 · Streaming & Storage

**Goal:** Read and record continuously from prepared SRAM windows while asynchronous media operations proceed; optimize for useful sustained throughput.

**Technical inputs:** D05, D06 The previous contract's final approval is also a mandatory sequencing gate.

**Design questions and constraints.** Define source/sink readiness, batch/range size, DMA handoff, lead/watermarks, buffer lifetime and failure policy; separate prefetch, recording drain and transactional saves, with no PB storage wait. Analyze actual R269 19-turn prototype as one implementation, not a requirement. Seek fewer CPU submissions and whole multi-sector transfers; bound service CPU work, measure media latency tails and sustained rates separately. Assess SPI clock, native SD 4-bit (often called SDIO), PIO/DMA and GPIO wiring/board variants; 4 bits/clock is not a guaranteed 4× throughput. External PSRAM/flash are staging arenas; baseline PB accesses internal SRAM only. Preserve load/save atomic visibility without promising power-loss durability.

**Required worked examples.** Mono PCM16 at 48 kHz, stereo stream, long loop, simultaneous record and playback, delayed data token, unavailable storage, save interrupted. Use concrete byte rates and queue budgets; identify when preload or refusal is necessary.

**Starting evidence.** R138/R140, R215, R232, R238, R247, R264, R269, R273, R279; existing board SD pin maps.

**Scope limit.** No storage driver or physical test here. Do not force concurrent saves into all profiles. Hardware capability and optional profiles remain explicit.

## D08 · Interaction & Shared State

**Goal:** Common control and state contracts across local panels, APC, P85, HID, OLED/LCD, browser and network.

**Technical inputs:** D02, D04, D06 The previous contract's final approval is also a mandatory sequencing gate.

**Design questions and constraints.** Define normalized inputs, ordered intents, applied results, shared parameter values and feedback projection, using existing communication and callable contracts. Minimize state duplication and generic registry machinery; show which owner applies values, and how controllers observe applied rather than queued state. Support UI revisions only when needed; avoid a universal transaction layer for a simple local control. Early BIOS owns minimal controls/RGB/OLED, hands off permanently and releases resources; no runtime recapture. Preserve the existing musical cable edit, release, jump and Panic semantics.

**Required worked examples.** Knob to shared value, APC route request, two controllers, held key during disconnect, feedback to pixels, BIOS handoff, editor change at boundary. Include no-display/headless mode.

**Starting evidence.** R210–R211, R216–R218, R220–R224, R239–R240, R256–R260, R263, R268, R272.

**Scope limit.** No UI workbench or full action system. Reuse D01–D06 primitives. Do not turn controller presentation into a kernel responsibility.

## D09 · Preemptible Lua Runtime

**Goal:** Allow optional interactive scripting without delaying the musical PB chain; suspend and resume Lua across time slices.

**Technical inputs:** D04, D05, D06, D08 The previous contract's final approval is also a mandatory sequencing gate.

**Design questions and constraints.** Compare coroutine/count hooks, a constrained resumable interpreter and isolated native execution context with hardware timer preemption. The desired exception is Lua only, not preemptive threading for other modules. Consider full native C stack, allocator/GC, reentrancy, interrupt masking, safe suspension points and resume overhead. Use private state/stack and async messages; never suspend while owning shared indispensable resources. Define the smallest contract between the scheduler and optional Lua provider and when it is safe to omit, freeze, detach or fall back to offline Lua. No guarantee until actual bounded suspension has been qualified.

**Required worked examples.** Long Lua loop, GC/string work, native binding, queued action, expiry during a turn, resumed continuation and teardown; PB continues with the last applied state. Contrast instruction-count cap with elapsed-cycle cap.

**Starting evidence.** R07, R43, R118, R129, R261, R214; Lua official C API/coroutine/hook documentation and relevant embedded implementations.

**Scope limit.** No VM implementation, full RTOS or speculative sandbox. If hard preemption cannot meet the contract, state that as an explicit qualification gap and preserve the offline alternative.

## D10 · Native Linking & Module Packaging

**Goal:** One reusable native package format and small prepared-image loader; no general linker on device.

**Technical inputs:** D03, D04, D06 The previous contract's final approval is also a mandatory sequencing gate.

**Design questions and constraints.** Specify sections/relocations, ABI/target key, imports/exports, context and immutable direct bindings, mutable port view once per block, shared helper/state/code lifetimes, init and stopped replacement, target-specific placement and audit metadata. Preserve 2 KiB allocation units and independent memory profiles, 64-byte data blocks; do not entangle them with ISA compatibility. C++ source header should express simple C-callable boundary and layout without making ELF parser or runtime loader dynamic. Handle link cycles separately from initialization and recursive execution.

**Required worked examples.** One native synth with helper at two addresses, code shared by three contexts, live route view update without relinking, wrong target and missing dependency, stopped image swap.

**Starting evidence.** R16/R17, R35/R36, R132, R213, R234, R236, R252, R255, R267; ELF/Arm ABI and GNU linker precedents.

**Scope limit.** No new compiler/loader here. Scope the relocation set to demonstrated needs; use exact target/ABI qualification rather than speculative portability layers.

## D11 · Browser Configuration & Validation

**Goal:** One browser/PC configuration path that can validate uniform modules and build a prepared performance offline.

**Technical inputs:** D06, D07, D08, D10 The previous contract's final approval is also a mandatory sequencing gate.

**Design questions and constraints.** Specify the minimal common manifest/profile/plan vocabulary: boards, nodes, pins/buses/DMA/PIO, SRAM bank and arena allocation, core budgets, fixed workload, providers, buffer formats, service deadlines and readiness, compilation/linking, emulation/audit evidence, deployment. Prefer uniform module defaults and declarative checks to a solver for many arbitrary variants. Distinguish physical hard-real-time admission, provisional functional replay and unsupported configurations. Bound loops/calls using reviewed code paths; emulator counts are not cycles or universal WCET. Use actual selected image hashes and target-specific calibrated assumptions. Browser should be able to explain why an allocation fails; no hidden overcommit or automatic silent shrinking.

**Required worked examples.** One small valid graph, resource conflict, MIDI workload overload, shared code across voices, too much CPU, PSRAM read in PB, unsupported emulator path, alternate board/profile. Demonstrate what artifacts the user edits and what target receives.

**Starting evidence.** R212, R213, R234, R252, R253, R270, R274, R282; architecture 05–08.

**Scope limit.** No whole web app, universal WCET analyzer or full optimization solver. Only semantic data shapes and example checks; preserve ability to run tools natively.

## D12 · Distributed Processing & Deployment

**Goal:** Make the local shared-buffer model extend to independent processor address spaces and prepared deployment.

**Technical inputs:** D05, D06, D10, D11 The previous contract's final approval is also a mandatory sequencing gate.

**Design questions and constraints.** Specify TDM local-region copies, epoch and absolute frame identity, channel/slot ownership, independently chosen lead, separate ingress/egress cursors, deadline/loss/rejoin behavior, no pointers or global runtime barrier across nodes. Keep SWD for flashless bootstrap; assess optional TDM staged module replacement based on R280, distinguishing resident receiver from autonomous power-on. Controller can select/load/start plans and isolate failed workers; no arbitrary live relinking, no requirement to halt unrelated paths. Account for runtime and deployment traffic separately. Maintain known physical constraints of compute-board wiring.

**Required worked examples.** One controller plus three workers, two-node transport example, cold boot, one worker late or missing, stale generation, controlled code replacement and live routing with retained history. Explain which proof is simulated vs physical.

**Starting evidence.** R02, R21, R237, R254, R281, R280, R283; compute board hardware and original TDM ADRs.

**Scope limit.** No physical deployment or full inter-board driver. Do not assume probe-assisted results prove autonomous controller SWD or full-width TDM.

## Experimental validation, only after all contracts

All eight briefs are scoped experiments, not production implementation. An experiment may show a defect or that a chosen approach is unsuitable. Preserve the observed result; do not quietly change an approved contract to make a test pass. A material change returns to the Architect and both reviewers on Jill's authorization. V05, V06 and V07 require separate physical clearance; their offline portions may proceed as a separately authorized split if equipment is unavailable. V08 depends on V01–V04 and does not wait for missing physical equipment.

### V01 · Direct shared windows without mandatory leases

**Suggested owner:** `audio-buffers` · **Resources:** `offline` · **Inputs:** D12 finalized; D01, D06.

Compare ordinary pointer/index arithmetic with the R207 lease prototype using the original writable-history semantics. Show same-core ordered read/write, independent cursors, clear-on-recycle, planned cross-core/DMA publication. Reuse original v1/v2 fixtures, verify golden traces, compare copies/atomics, code size and linked helper cost. Use host/native/WASM and target builds. No bench access in this round.

**Close with:** reusable source and exact import path, pinned final contract versions and provider revisions, reproducible checks, actual results and resource/qualification limits. Publish a static or implementation-backed lab view where useful. A negative outcome may complete the investigation, but does not approve an unusable provider for a dependent round.

### V02 · One native voice kernel, multiple contexts

**Suggested owner:** `dsp-vm` · **Resources:** `offline` · **Inputs:** D12 finalized; D02, D03, D10.

Implement a representative monophonic kernel and run it with one, three and a larger admitted number of distinct voice states using one copy of code/tables; compare individual PB dispatch and a batched Voice Manager. Match expected release/steal and PCM, report actual code, per-voice state and instruction counts, include call overhead. Reuse R213/R229/R249; do not extrapolate cycle guarantees from counts.

Independently replay the D03 coverage audit above against the final contracts. Check inventory completeness, exercise remaining distinct processing shapes with runnable clients and publish the crosswalk with evidence and outstanding gaps.

**Close with:** reusable source and exact import path, pinned final contract versions and provider revisions, reproducible checks, actual results and resource/qualification limits. Publish a static or implementation-backed lab view where useful. A negative outcome may complete the investigation, but does not approve an unusable provider for a dependent round.

### V03 · One MIDI window across the processing chain

**Suggested owner:** `sequencer` · **Resources:** `offline` · **Inputs:** D12 finalized; D01, D02, D03; V01, V02.

Adapt a minimal sequencer, split/merge and voice adapter to the agreed format. Exercise full window, order, retrigger/releases, fanout, bounded capacity and overflow without arbitrary per-module message caps. Demonstrate no conversion between compatible providers; compare original traces. Publish small adapters and golden fixtures, not a complete player.

**Close with:** reusable source and exact import path, pinned final contract versions and provider revisions, reproducible checks, actual results and resource/qualification limits. Publish a static or implementation-backed lab view where useful. A negative outcome may complete the investigation, but does not approve an unusable provider for a dependent round.

### V04 · Whole-range asynchronous DMA streaming

**Suggested owner:** `object-store` · **Resources:** `offline` · **Inputs:** D12 finalized; D01, D04, D05, D07; V01.

Replace the R269 per-cell copying model with a bounded submit of a useful batch/range (e.g. 2 KiB) and separate HAL completion using an actual target DMA adapter build where supported. The PC/WASM backend must model independent progress, not fake 19 RR calls. Report CPU submissions, bytes per completion, buffer occupancy, service cadence, sustained read/drain and injected stalls. Reuse R215/R238/R269. Cross-build and audit the adapter; physical DMA timing belongs to V07 under assignment. No claim of physical SD/DMA timing from simulation.

**Close with:** reusable source and exact import path, pinned final contract versions and provider revisions, reproducible checks, actual results and resource/qualification limits. Publish a static or implementation-backed lab view where useful. A negative outcome may complete the investigation, but does not approve an unusable provider for a dependent round.

### V05 · SD SPI versus native SD 4-bit

**Suggested owner:** `object-store` · **Resources:** `bench` · **Inputs:** D12 finalized; D05, D07; V04.

On separately authorized, positively identified compatible hardware, compare SPI clock settings and native 4-bit SD over PIO/DMA or suitable native controller. Confirm six signals, wiring, card speed and existing connector/pin constraints; use safe verified fixtures, read-only first. Measure sustained multi-sector bandwidth, CPU occupancy, latency tails and refill behavior; distinguish card pauses from bus transfer time. No wiring changes, writes or flash without explicit permission. If no compatible fixture, deliver offline review/build and hold physical acceptance. Coordinator may choose the actual supported reservation before registration.

**Close with:** reusable source and exact import path, pinned final contract versions and provider revisions, reproducible checks, actual results and resource/qualification limits. Publish a static or implementation-backed lab view where useful. A negative outcome may complete the investigation, but does not approve an unusable provider for a dependent round.

### V06 · Suspend and resume Lua only

**Suggested owner:** `lua-runtime` · **Resources:** `bench rp2350` · **Inputs:** D12 finalized; D04, D06, D08, D09.

Implement the smallest D09 prototype with private state/stack and asynchronous command boundary. Compare count-hook vs elapsed-time preemption, resume continuity across native calls/GC/long work and verify PB deadlines. Begin with offline replay, target build and fault injection; physical preemption, IRQ/context/stack measurements only on assigned equipment. No general RTOS, no preemption of other modules. Keep offline Lua fallback; hold strict claims if unsafe or unbounded.

**Close with:** reusable source and exact import path, pinned final contract versions and provider revisions, reproducible checks, actual results and resource/qualification limits. Publish a static or implementation-backed lab view where useful. A negative outcome may complete the investigation, but does not approve an unusable provider for a dependent round.

### V07 · Two-core scheduling and SRAM/DMA placement

**Suggested owner:** `audio-buffers` · **Resources:** `bench rp2350` · **Inputs:** D12 finalized; D01, D05, D06, D07, D11; V01, V04.

Use a small composition with real PB jobs and actual DMA range transfers. Compare same/different bank placement and priorities, measure PB, IRQ, total transfer completion and end-to-end service cadence under bounded traffic. Include returning overrun deferral and safe fault detection; use linked ELF maps and real clock/profile. Reuse R271/R275/R284 (never broken pilots). Verify sustained streaming on the assigned memory path, not unapproved media; report observed maxima and remaining WCET assumptions separately.

**Close with:** reusable source and exact import path, pinned final contract versions and provider revisions, reproducible checks, actual results and resource/qualification limits. Publish a static or implementation-backed lab view where useful. A negative outcome may complete the investigation, but does not approve an unusable provider for a dependent round.

### V08 · Minimal composition using finalized contracts

**Suggested owner:** `virtual-rig` · **Resources:** `offline` · **Inputs:** D12 finalized; D01, D02, D03, D04, D05, D06, D07, D08, D10, D11, D12; V01, V02, V03, V04.

Compose a small PC/WASM slice: shared windows, MIDI source, one voice kernel with multiple contexts, callable routing, RR interaction, asynchronous prefetch and prepared offline plan. Add a second virtual node with explicit lead and optional prepared deployment. Verify exact trace parity, simple manifests, no unnecessary copies, no dropped admitted PB jobs, clear faults and clean teardown. Optional V05/V06/V07 evidence can inform a later physical deployment; never gate the offline slice on missing hardware or Lua. No full firmware/release.

**Required Circuit replay.** Run the same PC/WASM composition under Tracks and Rhythm using rights-safe synthetic fixtures and existing readers where supported. Reuse R200 at 48 kHz and 120 BPM. Lane A hits at frames 0, 3000 and 7000 (flip), repeated 12000 frames later. Lane B holds for 24000 frames. Compare exact cut frames and PCM against the reference, repeat with the flipped slot missing (cut to silence), and verify stale releases spare replacements and independent lanes. Keep Tracks synth chords polyphonic.

Add a separate chained-pattern scene transition with microtiming across frames 31/32, fixed probability draws covering play and skip, automation and an explicit choke pair. Compare ordered actions, control values and audio across local and prepared remote schedules after declared lead compensation. Record bounds, missed jobs and teardown. Check byte-identical untouched round trip, one scoped edit preserving unknown bytes and a restrictive export preview with cancellation leaving originals untouched. Report unsupported mappings explicitly. Separate format evidence, simulated behavior, sound and untested device equivalence.

**Close with:** reusable source and exact import path, pinned final contract versions and provider revisions, reproducible checks, actual results and resource/qualification limits. Publish a static or implementation-backed lab view where useful. A negative outcome may complete the investigation, but does not approve an unusable provider for a dependent round.

## Primary source references

- [Current architecture](../../firmware/architecture/README.md), [timing and module execution](../../firmware/architecture/08-module-execution-and-timing.md), [native modules](../../firmware/architecture/03-native-modules-and-linking.md), [memory and clock](../../firmware/architecture/02-memory-buffers-and-clock.md), [storage](../../firmware/architecture/04-storage-and-streaming.md).
- [57-unit / 90-capability package plan](../../firmware/inventory/07-binary-module-plan.md), [HAL families](../../firmware/inventory/06-hal-device-families.md), [evidence register](../../firmware/inventory/05-evidence.md), [earlier round plan and result links](../orchestration/rounds/FIRMWARE.md).
- [Original track windows](../audio-buffers/docs/adr/0002-preconfigure-track-windows.md), [writable rings](../audio-buffers/docs/adr/0004-writable-circular-tracks.md), [cooperative playback](../audio-buffers/docs/adr/0005-cooperative-playback.md), [MIDI time slots](../audio-buffers/docs/adr/0007-send-midi-in-time-slots.md), [wire slot numbering](../audio-buffers/docs/adr/0011-keep-wire-slot-numbers.md), [single-core patch order](../dsp-vm/docs/adr/0010-single-core-patch-execution.md).
- [miniMIDI v1 slot code](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_DSP.h) and [USB adapter](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_Audio.cpp).
- Key result reports: [R207](../audio-buffers/r207/README.md), [R214](../virtual-rig/r214/README.md), [R223](../patchbay/r223/README.md), [R234](../dsp-vm/r234/README.md), [R249](../dsp-vm/r249/README.md), [R252](../dsp-vm/r252/README.md), [R261](../lua-runtime/r261/README.md), [R269](../object-store/r269/README.md), [R271](../probe-hub/r271/README.md), [R275](../audio-buffers/r275/README.md), [R279](../object-store/r279/README.md), [R280](../audio-buffers/r280/README.md), [R282](../virtual-rig/r282/README.md), [R283](../virtual-rig/r283/README.md), [R284](../probe-hub/r284/README.md). Read full result, code and relevant evidence instead of treating these labels as pass certificates.

The earlier 81-round snapshot is pinned at [b24cc98](https://github.com/NevynIt/miniMIDI-v2/tree/b24cc980418aaf04cda4b92ff6c2e797a6c0dfd2); local Labs may have more recent evidence. The first Architect task of each contract checks the current use-case inventory and source revisions. No contract header is pre-authored by this plan: the Architect and reviews own those decisions.
