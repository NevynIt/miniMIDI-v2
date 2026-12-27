# miniMIDI v2 — Modular firmware research plan

**Proposed coordination brief · English · 27 December 2026**  
**Scope:** 57 development units / 90 logical capabilities, plus isolated architecture, HAL, timing and integration checks.  
**Status:** planning only. No round is claimed, started, completed or registered in the live queue by this document.

## 1. Strategy

The aim is not to build a second Crossing or a miniature final firmware in every lab. The aim is to create independently testable, reusable providers and establish the limits of their contracts before the final firmware teams assemble them. Use the existing labs/owners and give each experiment a narrow question, a durable code/test handoff and an explicit finish condition. Reuse earlier work when it satisfies the **current** contract; adapt it only where necessary. A successful old test is not a new timing qualification.

| Track | Proposed rounds | Purpose |
|---|---:|---|
| Processing | 24 | All Processing units, independent PB/RR fixtures |
| Interaction | 11 | All surface/console modules against fake devices and action providers |
| Libraries | 8 | Bounded callable services and prepared data |
| Engine | 9 | Independently owned runtime components |
| PC Tools | 5 | Toolchain, planner, browser and conformance infrastructure |
| Additional foundation splits | 7 | Split E02 into five investigations, T02 into three, T03 into two |
| HAL contracts | 5 | One representative virtual/host adapter for each interface family |
| Physical qualification | 9 | Separate measurements/adapter qualification; conditional on hardware |
| Small integration gates | 3 | Local, distributed simulated, one real admitted/reference schedule |
| **Total** | **81** | **57 primary targets plus 24 focused supporting checks** |

The 57 primary IDs follow the [current binary plan](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md). The additional 24 are not new production modules. They avoid turning scheduler, compiler, HAL or hardware qualification into a monolithic round. Do not treat 81 as a mandatory upfront backlog: choose only the useful next investigations, close reusable handoffs, then expand. 57 + 7 + 5 = 69 independent development/contract rounds; 9 conditional physical and 3 integration gates (2 offline, 1 physical), for 71 offline and 10 physical rounds in total.

### Why these particular experiments

- **Most important architectural unknowns:** bounded nonpreemptive scheduling and overrun recovery, coherent block bindings without per-sample indirection, actual native load/link/ABI, machine-code bounded-work validation, SRAM-only hot-path closure, interrupt/DMA and dual-core timing interference, async service progress and ready-window sizing.
- **Algorithm work:** standalone synth, mixer, MIDI, sequencing, recorder and effects can reuse existing code and fixtures. They must be packaged independently, not wait for the full rack, storage, UI, browser or deployment manager. Generated module testing is performed on the actual target binary, not a WASM timing surrogate.
- **Libraries and interaction:** test callable limits and action semantics independently. Expensive operations are queued, stepped, or performed offline; no requirement that every library has a scheduled job.
- **HAL:** first fix the protocol contract using one representative virtual adapter per family. Other hardware variants reuse it; their electrical/transport limits remain independent qualification work. The five families are communication streams, PCM/audio, normalized controls, pixels, and storage. SWD/TDM/IRQ/boot are infrastructure.
- **Physical work:** test one hardware question at a time; don't wait for all the hardware before developing the PC/WASM implementation. Do not equate instruction counts, measured maxima or a simulated queue with absolute WCET. Strict admission requires a justified bound for the actual image/profile. External PSRAM, flash and SD are staged outside baseline PB; no fitted hardware is assumed.

## 2. Coordination and finish rules

This is a **proposal**, not a change to the live experiment ledger. IDs `FW-*` are stable design-plan identifiers, not valid `Rnnn` claims. At source commit `3a51b72`, the ordered plan includes R01–R185 (R32 is intentionally last). The live ignored `.runs.jsonl` and current bench/owner assignments were not inspected. The coordinator must reconcile with the actual current checkout before assigning new R IDs or merging with existing unfinished rounds. Do not renumber completed rounds, alter active claims, register new servers or change firmware as part of this planning brief. Only Jill starts/resumes work, per [queue guidance](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/labs/orchestration/rounds/README.md) and [agent guidance](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/labs/AGENTS.md). Use one owner per authorized round and the actual current parallelism/bench reservations. Owners here are **suggested existing lab domains**, not new session assignments. P85 Wrap already has rounds and a folder; confirm its active routing with the coordinator. Parked compiler/parser sources are reuse references, not a request to reactivate their servers.

**Requires** = a specifically necessary earlier handoff for this experiment, not every eventual product dependency. A lab may develop against a documented contract double for other dependencies. If a necessary upstream experiment closes with a negative result, do not interpret ledger `done` as interface qualification: hold the consumer, narrow it to an explicitly compatible substitute, or ask Jill to approve a revised contract. **Helpful** = optional new results that can improve the work in either order. **Reuse leads** = prior experiments or source areas to inspect; they are not claims of successful completion and do not require all those rounds to run again. The underlying [package plan](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md) remains the source for essential/optimal runtime dependencies; these are experiment-order dependencies.

### Standard handoff for every round

1. Pin the source and input contract revisions. State one question, tested scope and which provider or stub each fixture uses. Keep source portable; respect original code licenses and attribution.
2. Publish the reusable implementation in the owning lab's round folder (actual R ID after authorization), explicit headers/manifest/schema as appropriate, minimal examples, test command and golden inputs/outputs. Avoid copying a complete player. Record what the next owner imports and the producing commit/path. A test double is clearly labelled.
3. Test positive, boundary and one relevant failure case. For runtime entries record frames = 32 where PB, event/voice/loop/queue caps, inclusive callable limits, actual code/data/BSS/stack/heap and transitive SRAM closure where applicable. Host/WASM tests establish functional behavior; cross-build and emulator establish target instructions/ABI, not real cycles. Record target, clock, flags, code hash and assumptions for timing. No invented measurements.
4. Provide a small digital/visual workbench for behavior where useful using the **actual implementation**, not a mock reimplementation. Use existing lab pages and links; comply with lab guidance. Physical flashing/audio access only under separate authorized reservation; use digital captures and silent outputs by default. No extra agents run automatically.
5. Close the investigation when the declared acceptance cases have an evidence-backed outcome (pass, measured fail, unsupported/unqualified) or hold with a resumable blocker. Publish reproducible tests, resource limits, remaining limitations and consumer handoff. No broad release or unrelated component development. A usable interface can be delivered before physical qualification; strict deployment cannot silently use provisional bounds.

### Priority and useful concurrency

Start **FW-T05** alone to establish the minimal fixture/contract handshake, not a complete framework. After it, an effective first parallel wave on distinct existing domains is FW-E02-MEM (audio-buffers), FW-T02 (dsp-vm), FW-T01 (stack-boot), FW-HAL-COMM (usb-descriptors). FW-E02-CLOCK, FW-HAL-CONTROL, FW-HAL-PIXEL and FW-E08 are alternate ready work; choose according to actual owner availability. Do not wait for all members of a wave to finish. There is no physical prerequisite for the ordinary portable implementation track.

Next prioritize the scheduler (FW-E02), asynchronous queues (FW-E02-ASYNC), offline link (FW-T02-LINK), timing audit (FW-T02-AUDIT), loader (FW-E02-LOAD), and the representative synth/patchbay/panel/prefetch (FW-P08, FW-L01, FW-I03, FW-P24). FW-T03 and FW-T03-TIME produce admitted plan arithmetic and explicit qualification state; FW-T04 exposes it in the browser. Physical timing (FW-Q01/Q02) can start once their own prerequisites and equipment are ready, without waiting for UI or other musical modules. The first local integration (FW-G01) proves a minimal architecture slice, not a complete firmware. Continue the other independent branches as ready.

## 3. Dependency overview

```mermaid
flowchart LR
  C[FW-T05: contracts and fixture] --> M[Memory, clock, async]
  C --> N[Native compile, link, audit]
  C --> H[Five virtual HAL contracts]
  C --> B[Board config and boot]
  M --> S[Cooperative scheduler]
  N --> L[Prepared loader]
  N --> V[Per-core timing planner]
  B --> V
  S --> V
  H --> P[Standalone PB, RR, Libraries, Interaction]
  M --> P
  L --> W[Browser Workbench]
  V --> W
  P --> G[Minimal local slice]
  W --> G
  N --> Q[Separate physical timing and HAL qualification]
  G --> D[Simulated distributed slice]
  G --> X[Selected physical reference]
  Q --> X
```

This overview deliberately omits many independent paths. The detailed table and JSON provide the complete directed acyclic graph. A wave is its earliest prerequisite depth if all handoffs pass, not an instruction to start everything together. The longest dependency path is shown by the explorer. No `Requires` edge from an offline round points to a physical round.

| Dependency wave | Eligible after its own prerequisites | Round IDs |
|---|---:|---|
| 0 | 1 | FW-T05 |
| 1 | 9 | FW-E08, FW-E02-MEM, FW-E02-CLOCK, FW-T01, FW-T02, FW-E01, FW-HAL-COMM, FW-HAL-CONTROL, FW-HAL-PIXEL |
| 2 | 22 | FW-HAL-AUDIO, FW-E02-ASYNC, FW-E02, FW-T02-LINK, FW-E07, FW-E03, FW-E04, FW-L01, FW-L02, FW-P08, FW-I03, FW-P01, FW-P03, FW-P04, FW-P05, FW-P17, FW-P18, FW-P21, FW-P22, FW-I04, FW-I08, FW-Q06 |
| 3 | 18 | FW-HAL-STORAGE, FW-T02-AUDIT, FW-E02-LOAD, FW-L03, FW-T03, FW-P02, FW-P06, FW-P07, FW-P09, FW-P10, FW-P11, FW-P12, FW-P13, FW-P14, FW-P16, FW-L07, FW-I05, FW-E06 |
| 4 | 18 | FW-L06, FW-P24, FW-T03-TIME, FW-E09, FW-L04, FW-P15, FW-P19, FW-P20, FW-L05, FW-P23, FW-I01, FW-I02, FW-I06, FW-I07, FW-I09, FW-I11, FW-E05, FW-Q01 |
| 5 | 10 | FW-T04, FW-L08, FW-I10, FW-Q02, FW-Q03, FW-Q04, FW-Q05, FW-Q07, FW-Q08, FW-Q09 |
| 6 | 1 | FW-G01 |
| 7 | 2 | FW-G02, FW-G03 |

## 4. All 81 round briefs

Use the exact source unit links for scope. The proposed round acceptance is deliberately narrower than a final product release; when a unit contains multiple algorithms, test the representative common contract and explicit selected variants, record any unsupported subfeatures. Hardware-specific variants can receive later isolated rounds. Sizes S/M/L are relative effort, not time estimates.

### FW-T05 — Freeze the minimal experiment contract and deterministic test runner

<a id="fw-t05"></a>

**Target:** [T05](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#t05) · **Owner suggestion:** `probe-hub` · **Size:** M · **Resource:** offline · **Wave:** 0

**Requires:** None  
**Helpful:** None  
**Directly unlocks:** [FW-E08](#fw-e08), [FW-E02-MEM](#fw-e02-mem), [FW-E02-CLOCK](#fw-e02-clock), [FW-T01](#fw-t01), [FW-T02](#fw-t02), [FW-E01](#fw-e01), [FW-HAL-COMM](#fw-hal-comm), [FW-HAL-CONTROL](#fw-hal-control), [FW-HAL-PIXEL](#fw-hal-pixel), [FW-E07](#fw-e07), [FW-E04](#fw-e04), [FW-L03](#fw-l03), [FW-L07](#fw-l07), [FW-L05](#fw-l05)

**Experiment and reusable handoff:** Versioned C headers and fixture format, fake 32-frame clock, module-call harness, golden trace comparator, result/footprint template.

**Acceptance / finish:** A dummy PB, RR and callable entry build independently on native PC; synthetic clock, event window and negative fixture reproduce; consumers can import headers without the full player.

**Reuse leads (inspect first):** R26 signal inspection; R159 target parity; R178 serialized player API; architecture timing chapter.

### FW-E01 — Start a minimal bootstrap without a musical engine

<a id="fw-e01"></a>

**Target:** [E01](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#e01) · **Owner suggestion:** `stack-boot` · **Size:** M · **Resource:** offline · **Wave:** 1

**Requires:** [FW-T05](#fw-t05)  
**Helpful:** [FW-T01](#fw-t01)  
**Directly unlocks:** [FW-E03](#fw-e03), [FW-E05](#fw-e05), [FW-Q09](#fw-q09)

**Experiment and reusable handoff:** Portable boot state machine, fake ROM/HAL, board capability and serial commissioning fixture, stock cross-builds where applicable.

**Acceptance / finish:** Cold/unconfigured/invalid-plan cases reach explicit recoverable state; no SD-dependent bootstrap circularity; demonstrate no full player dependency.

**Reuse leads (inspect first):** R23, R40, R44, R184; existing bootstrap notes.

### FW-E02-CLOCK — Prove the absolute audio-frame/block clock

<a id="fw-e02-clock"></a>

**Target:** [Foundation split](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/architecture/08-module-execution-and-timing.md) · **Owner suggestion:** `sequencer` · **Size:** S · **Resource:** offline · **Wave:** 1

**Requires:** [FW-T05](#fw-t05)  
**Helpful:** None  
**Directly unlocks:** [FW-HAL-AUDIO](#fw-hal-audio), [FW-E02](#fw-e02), [FW-L01](#fw-l01), [FW-P05](#fw-p05), [FW-P02](#fw-p02), [FW-P21](#fw-p21), [FW-E06](#fw-e06)

**Experiment and reusable handoff:** 32-frame clock and deterministic tick source; epoch and start-frame fixture.

**Acceptance / finish:** Exactly 32 frames per tick, stable epoch, wrap/long-run and independent tempo cases; no wall-clock sleeps in tests.

**Reuse leads (inspect first):** audio-buffers ADR 0006/0011; R160.

### FW-E02-MEM — Prove arena, circular windows and publication semantics

<a id="fw-e02-mem"></a>

**Target:** [Foundation split](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/architecture/08-module-execution-and-timing.md) · **Owner suggestion:** `audio-buffers` · **Size:** M · **Resource:** offline · **Wave:** 1

**Requires:** [FW-T05](#fw-t05)  
**Helpful:** None  
**Directly unlocks:** [FW-HAL-AUDIO](#fw-hal-audio), [FW-E02-ASYNC](#fw-e02-async), [FW-E02](#fw-e02), [FW-E02-LOAD](#fw-e02-load), [FW-L01](#fw-l01), [FW-L02](#fw-l02), [FW-P08](#fw-p08), [FW-P01](#fw-p01), [FW-P03](#fw-p03), [FW-P04](#fw-p04), [FW-P02](#fw-p02), [FW-P06](#fw-p06), [FW-P07](#fw-p07), [FW-P17](#fw-p17), [FW-P11](#fw-p11), [FW-P13](#fw-p13), [FW-P14](#fw-p14), [FW-P18](#fw-p18), [FW-P20](#fw-p20), [FW-P21](#fw-p21), [FW-P22](#fw-p22), [FW-E06](#fw-e06), [FW-Q02](#fw-q02)

**Experiment and reusable handoff:** Arena/view implementation, 64-byte PCM allocation, history/current/future fixture and publication API.

**Acceptance / finish:** Wrap and recycle only the intended future cell; writable history preserved; multiple read views and exclusive writer publication tested; no global barrier.

**Reuse leads (inspect first):** audio-buffers ADRs 0002/0004/0005; R15; R97.

### FW-E08 — Qualify shared numerical primitives

<a id="fw-e08"></a>

**Target:** [E08](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#e08) · **Owner suggestion:** `dsp-vm` · **Size:** S · **Resource:** offline · **Wave:** 1

**Requires:** [FW-T05](#fw-t05)  
**Helpful:** None  
**Directly unlocks:** [FW-P08](#fw-p08), [FW-P03](#fw-p03), [FW-P04](#fw-p04), [FW-P09](#fw-p09), [FW-P10](#fw-p10), [FW-P17](#fw-p17), [FW-P11](#fw-p11), [FW-P14](#fw-p14), [FW-P15](#fw-p15), [FW-P16](#fw-p16), [FW-P18](#fw-p18), [FW-P19](#fw-p19)

**Experiment and reusable handoff:** Portable fixed-point/float helpers, saturation/rounding and table fixtures, ARM object audit.

**Acceptance / finish:** Boundary vectors agree with reference under declared numeric profile; record helper imports and SRAM code/data; no mandatory shared rack.

**Reuse leads (inspect first):** R132 Atlas; R159; retired fixed-point and synth-engine references.

### FW-HAL-COMM — Validate one bidirectional communication-stream contract

<a id="fw-hal-comm"></a>

**Target:** [HAL contract](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/06-hal-device-families.md) · **Owner suggestion:** `usb-descriptors` · **Size:** M · **Resource:** offline · **Wave:** 1

**Requires:** [FW-T05](#fw-t05)  
**Helpful:** None  
**Directly unlocks:** [FW-E07](#fw-e07), [FW-E04](#fw-e04), [FW-P01](#fw-p01), [FW-P22](#fw-p22), [FW-P23](#fw-p23), [FW-I01](#fw-i01), [FW-I02](#fw-i02), [FW-I04](#fw-i04), [FW-I06](#fw-i06), [FW-I11](#fw-i11), [FW-Q03](#fw-q03), [FW-Q04](#fw-q04), [FW-G01](#fw-g01)

**Experiment and reusable handoff:** Fake/native USB MIDI and CDC or UART adapters, distinct MIDI window and byte RX/TX queue fixtures.

**Acceptance / finish:** Preserve MIDI order and port identity without mandatory event timestamps; byte framing, bounded capacity/BUSY, disconnect and response buffers; no Lua parser in HAL.

**Reuse leads (inspect first):** R122, R84, R43 console; USB descriptor lab.

### FW-HAL-CONTROL — Normalize physical/virtual control inputs

<a id="fw-hal-control"></a>

**Target:** [HAL contract](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/06-hal-device-families.md) · **Owner suggestion:** `probe-hub` · **Size:** M · **Resource:** offline · **Wave:** 1

**Requires:** [FW-T05](#fw-t05)  
**Helpful:** None  
**Directly unlocks:** [FW-E03](#fw-e03), [FW-I03](#fw-i03), [FW-P22](#fw-p22), [FW-I05](#fw-i05), [FW-I07](#fw-i07), [FW-I09](#fw-i09), [FW-Q06](#fw-q06), [FW-G01](#fw-g01)

**Experiment and reusable handoff:** Button/encoder/axis/contact and gate/CV fixture adapters, event and value schema.

**Acceptance / finish:** Relative and absolute reports, edges, release/disconnect, ordering and calibrated-value metadata preserved; no musical mapping in HAL.

**Reuse leads (inspect first):** R162 HAT model; HID requirement; button/encoder briefs.

### FW-HAL-PIXEL — Unify pixel surfaces without musical feedback logic

<a id="fw-hal-pixel"></a>

**Target:** [HAL contract](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/06-hal-device-families.md) · **Owner suggestion:** `apc-emulator` · **Size:** M · **Resource:** offline · **Wave:** 1

**Requires:** [FW-T05](#fw-t05)  
**Helpful:** None  
**Directly unlocks:** [FW-E03](#fw-e03), [FW-I04](#fw-i04), [FW-I07](#fw-i07), [FW-I08](#fw-i08), [FW-Q06](#fw-q06), [FW-G01](#fw-g01)

**Experiment and reusable handoff:** Packed monochrome, RGB565 and RGB pixel views; simulated OLED, strip/matrix and LCD sink.

**Acceptance / finish:** Golden frames and geometry/stride/format conversion; independent instances; APC lamp protocol stays MIDI rather than pixels.

**Reuse leads (inspect first):** R162; R157; pixel and LED briefs.

### FW-T01 — Compile a small declarative board and performance description

<a id="fw-t01"></a>

**Target:** [T01](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#t01) · **Owner suggestion:** `stack-boot` · **Size:** M · **Resource:** offline · **Wave:** 1

**Requires:** [FW-T05](#fw-t05)  
**Helpful:** None  
**Directly unlocks:** [FW-T03](#fw-t03), [FW-T04](#fw-t04)

**Experiment and reusable handoff:** Versioned schemas, parser, fixture descriptors for generic RP2040/RP2350, errors and canonical output.

**Acceptance / finish:** Valid minimal profiles round-trip; reject unknown resources, invalid sizes and unsupported schema; no linker or device necessary.

**Reuse leads (inspect first):** parked config-compiler/parser-engine code; R23; board profiles.

### FW-T02 — Generate and package one actual native module

<a id="fw-t02"></a>

**Target:** [T02](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#t02) · **Owner suggestion:** `dsp-vm` · **Size:** M · **Resource:** offline · **Wave:** 1

**Requires:** [FW-T05](#fw-t05)  
**Helpful:** [FW-E08](#fw-e08)  
**Directly unlocks:** [FW-T02-LINK](#fw-t02-link)

**Experiment and reusable handoff:** Reproducible C/C++ builds for M0+/M33, section/relocation/import metadata, manifest packer and test objects.

**Acceptance / finish:** Code, rodata, data and BSS plus imports/lifecycle represented; target variants distinct; one package independent of memory profile; reject malformed/unsupported object.

**Reuse leads (inspect first):** R17, R35 packer, R132, R159.

### FW-E02 — Prove the cooperative per-core scheduler

<a id="fw-e02"></a>

**Target:** [E02](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#e02) · **Owner suggestion:** `virtual-rig` · **Size:** M · **Resource:** offline · **Wave:** 2

**Requires:** [FW-E02-MEM](#fw-e02-mem), [FW-E02-CLOCK](#fw-e02-clock)  
**Helpful:** [FW-E02-ASYNC](#fw-e02-async), [FW-E07](#fw-e07)  
**Directly unlocks:** [FW-T03-TIME](#fw-t03-time), [FW-E09](#fw-e09), [FW-G01](#fw-g01)

**Experiment and reusable handoff:** PB order, per-core RR cursor, inclusive-call budgets, synthetic elapsed-time source, overrun and missed-deadline traces.

**Acceptance / finish:** All active PB jobs once per 32 frames; one bounded RR turn/core/block; returning PB overrun defers RR without cursor loss; true deadline miss distinct; no same-instance concurrent dispatch.

**Reuse leads (inspect first):** R16/R17 job fixtures; R164/R178 runners; timing contract.

### FW-E02-ASYNC — Prove bounded request/completion and ownership

<a id="fw-e02-async"></a>

**Target:** [Foundation split](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/architecture/08-module-execution-and-timing.md) · **Owner suggestion:** `object-store` · **Size:** M · **Resource:** offline · **Wave:** 2

**Requires:** [FW-E02-MEM](#fw-e02-mem)  
**Helpful:** [FW-E02-CLOCK](#fw-e02-clock)  
**Directly unlocks:** [FW-HAL-STORAGE](#fw-hal-storage), [FW-L03](#fw-l03), [FW-P24](#fw-p24), [FW-L04](#fw-l04), [FW-I11](#fw-i11)

**Experiment and reusable handoff:** Fixed-capacity queue, request token, ready-range publication and deterministic delayed worker.

**Acceptance / finish:** ACCEPTED/BUSY/ERROR bounded; queue-full and cancellation/retirement tested; no waits or stale completion on reuse; result remains unavailable until published.

**Reuse leads (inspect first):** R138 API, R161; shared memory/async chapter.

### FW-E03 — Prove BIOS boot-only interaction and handoff

<a id="fw-e03"></a>

**Target:** [E03](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#e03) · **Owner suggestion:** `stack-boot` · **Size:** M · **Resource:** offline · **Wave:** 2

**Requires:** [FW-E01](#fw-e01), [FW-HAL-CONTROL](#fw-hal-control), [FW-HAL-PIXEL](#fw-hal-pixel)  
**Helpful:** [FW-E07](#fw-e07), [FW-E09](#fw-e09)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Minimal BIOS state machine with fake control/OLED/RGB/serial adapters and ownership transition.

**Acceptance / finish:** Boot state/menu works before complex UI; handoff stops BIOS jobs and releases its working allocation; no automatic reacquire after boot.

**Reuse leads (inspect first):** Stack Boot/BIOS design; UI briefs.

### FW-E04 — Discover stable endpoints and stack identities

<a id="fw-e04"></a>

**Target:** [E04](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#e04) · **Owner suggestion:** `stack-boot` · **Size:** M · **Resource:** offline · **Wave:** 2

**Requires:** [FW-T05](#fw-t05), [FW-HAL-COMM](#fw-hal-comm)  
**Helpful:** [FW-E01](#fw-e01), [FW-E07](#fw-e07)  
**Directly unlocks:** [FW-E05](#fw-e05)

**Experiment and reusable handoff:** Capability registry and synthetic device/board tree with attach/detach events.

**Acceptance / finish:** Duplicate VID/PID separated by path/generation; spacer holes not termination; reconnect lifecycle; bounded update/lookup.

**Reuse leads (inspect first):** R123, R163, R158; stack discovery evidence.

### FW-E07 — Prove nonblocking diagnostics and console transport

<a id="fw-e07"></a>

**Target:** [E07](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#e07) · **Owner suggestion:** `probe-hub` · **Size:** S · **Resource:** offline · **Wave:** 2

**Requires:** [FW-T05](#fw-t05), [FW-HAL-COMM](#fw-hal-comm)  
**Helpful:** [FW-E02](#fw-e02)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Bounded trace ring, counters, sink adapter, command/result queue.

**Acceptance / finish:** Full log queue returns bounded status; overrun/underrun/IRQ counters recorded; console detach no effect on PB; no blocking printing.

**Reuse leads (inspect first):** R26, R43, Probe Hub diagnostics.

### FW-HAL-AUDIO — Validate the 32-frame audio endpoint contract

<a id="fw-hal-audio"></a>

**Target:** [HAL contract](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/06-hal-device-families.md) · **Owner suggestion:** `audio-buffers` · **Size:** M · **Resource:** offline · **Wave:** 2

**Requires:** [FW-E02-MEM](#fw-e02-mem), [FW-E02-CLOCK](#fw-e02-clock)  
**Helpful:** None  
**Directly unlocks:** [FW-E06](#fw-e06), [FW-Q04](#fw-q04), [FW-Q05](#fw-q05), [FW-G01](#fw-g01)

**Experiment and reusable handoff:** PCM16 mono source/sink adapter, stereo channel pair, synthetic DMA/readiness model.

**Acceptance / finish:** Bit-exact digital ramp/impulse over ring wrap; lead, underrun and independent channel ownership explicit; no device calls in PB.

**Reuse leads (inspect first):** R02, R21, R97, R122.

### FW-I03 — Build one reusable local-panel gesture module

<a id="fw-i03"></a>

**Target:** [I03](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#i03) · **Owner suggestion:** `apc-emulator` · **Size:** S · **Resource:** offline · **Wave:** 2

**Requires:** [FW-HAL-CONTROL](#fw-hal-control)  
**Helpful:** [FW-L01](#fw-l01), [FW-L02](#fw-l02), [FW-L03](#fw-l03), [FW-HAL-PIXEL](#fw-hal-pixel)  
**Directly unlocks:** [FW-G01](#fw-g01)

**Experiment and reusable handoff:** RR action/gesture interpreter with fake controls and dummy action sink.

**Acceptance / finish:** Tap/hold/encoder/modifier traces correct, bounded work per turn, no hardware registers or full UI required.

**Reuse leads (inspect first):** R162, panel surface and buttons briefs.

### FW-I04 — Project musical state to light surfaces

<a id="fw-i04"></a>

**Target:** [I04](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#i04) · **Owner suggestion:** `apc-emulator` · **Size:** M · **Resource:** offline · **Wave:** 2

**Requires:** [FW-HAL-PIXEL](#fw-hal-pixel), [FW-HAL-COMM](#fw-hal-comm)  
**Helpful:** [FW-I01](#fw-i01), [FW-I02](#fw-i02), [FW-P03](#fw-p03), [FW-L03](#fw-l03)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Reusable Key Lights, palette and LED feedback renderer.

**Acceptance / finish:** Golden 8x8/strip and independent key geometry; APC-specific output remains MIDI via adapter; no action interpretation required.

**Reuse leads (inspect first):** R152, R157; Key Lights brief.

### FW-I08 — Render bounded OLED/text status

<a id="fw-i08"></a>

**Target:** [I08](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#i08) · **Owner suggestion:** `probe-hub` · **Size:** S · **Resource:** offline · **Wave:** 2

**Requires:** [FW-HAL-PIXEL](#fw-hal-pixel)  
**Helpful:** [FW-E07](#fw-e07), [FW-L03](#fw-l03), [FW-I03](#fw-i03), [FW-E03](#fw-e03)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Monochrome text/status renderer and font/packing fixture.

**Acceptance / finish:** 128x64 golden frames, page/change coalescing, independent view; verify bounded update and main UI distinct from BIOS.

**Reuse leads (inspect first):** R136, OLED and panel briefs.

### FW-L01 — Publish a live Patchbay binding revision

<a id="fw-l01"></a>

**Target:** [L01](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#l01) · **Owner suggestion:** `patchbay` · **Size:** M · **Resource:** offline · **Wave:** 2

**Requires:** [FW-E02-MEM](#fw-e02-mem), [FW-E02-CLOCK](#fw-e02-clock)  
**Helpful:** [FW-E02](#fw-e02), [FW-E04](#fw-e04), [FW-P01](#fw-p01), [FW-P03](#fw-p03)  
**Directly unlocks:** [FW-G01](#fw-g01)

**Experiment and reusable handoff:** Callable graph/binding API and block-snapshot fixture, prevalidated alternatives.

**Acceptance / finish:** One source fanout with independent views/no copy; edits coherent at next eligible block; incompatible/invalid order rejected; no synthetic releases on cable edit; mix/merge separate.

**Reuse leads (inspect first):** R06, R158; routing ADRs.

### FW-L02 — Publish a bounded shared parameter bank

<a id="fw-l02"></a>

**Target:** [L02](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#l02) · **Owner suggestion:** `dsp-vm` · **Size:** M · **Resource:** offline · **Wave:** 2

**Requires:** [FW-E02-MEM](#fw-e02-mem)  
**Helpful:** [FW-E08](#fw-e08), [FW-P04](#fw-p04)  
**Directly unlocks:** [FW-I05](#fw-i05), [FW-I09](#fw-i09)

**Experiment and reusable handoff:** Typed values/units, writer order and snapshot implementation.

**Acceptance / finish:** Bounded set/get, coherent revision, range checks and remote-ready fixture; no mandatory DSP register lookup per sample.

**Reuse leads (inspect first):** R05, R128, existing Shared Values.

### FW-P01 — Transform MIDI windows without owning the Patchbay

<a id="fw-p01"></a>

**Target:** [P01](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p01) · **Owner suggestion:** `dsp-vm` · **Size:** M · **Resource:** offline · **Wave:** 2

**Requires:** [FW-E02-MEM](#fw-e02-mem), [FW-HAL-COMM](#fw-hal-comm)  
**Helpful:** [FW-L01](#fw-l01), [FW-L02](#fw-l02)  
**Directly unlocks:** [FW-G02](#fw-g02)

**Experiment and reusable handoff:** Bounded merge/split/transpose/scale/harmony/CC and note-state entry.

**Acceptance / finish:** Golden ordered events, maximum event/fanout bounds, Note On zero/release, explicit overflow; no timestamp requirement on HAL messages.

**Reuse leads (inspect first):** R158, MSP scope, R128.

### FW-P03 — Mix audio blocks as an ordinary processing module

<a id="fw-p03"></a>

**Target:** [P03](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p03) · **Owner suggestion:** `patchbay` · **Size:** M · **Resource:** offline · **Wave:** 2

**Requires:** [FW-E02-MEM](#fw-e02-mem), [FW-E08](#fw-e08)  
**Helpful:** [FW-L01](#fw-l01), [FW-L02](#fw-l02), [FW-HAL-AUDIO](#fw-hal-audio)  
**Directly unlocks:** [FW-G02](#fw-g02)

**Experiment and reusable handoff:** Multi-input/output mono PCM mixer, gain/pan/ramp/meter helpers.

**Acceptance / finish:** Known tones, saturation, mute vs processing, wet/dry and maximum channel count; no graph editing in mixer.

**Reuse leads (inspect first):** R158, Crossing footprint, R97.

### FW-P04 — Process modulation using the same buffer ABI

<a id="fw-p04"></a>

**Target:** [P04](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p04) · **Owner suggestion:** `dsp-vm` · **Size:** M · **Resource:** offline · **Wave:** 2

**Requires:** [FW-E02-MEM](#fw-e02-mem), [FW-E08](#fw-e08)  
**Helpful:** [FW-L02](#fw-l02), [FW-P05](#fw-p05), [FW-P01](#fw-p01)  
**Directly unlocks:** [FW-P16](#fw-p16)

**Experiment and reusable handoff:** LFO/pulse/envelope/follower/curve/slew kernels.

**Acceptance / finish:** Known phase and rate, deterministic control and audio-rate output, bounded parameters and reset; optional MIDI mapping tested with stub.

**Reuse leads (inspect first):** R05, R128, R159.

### FW-P05 — Map musical transport onto the absolute block clock

<a id="fw-p05"></a>

**Target:** [P05](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p05) · **Owner suggestion:** `sequencer` · **Size:** M · **Resource:** offline · **Wave:** 2

**Requires:** [FW-E02-CLOCK](#fw-e02-clock)  
**Helpful:** [FW-HAL-COMM](#fw-hal-comm), [FW-E06](#fw-e06), [FW-L03](#fw-l03)  
**Directly unlocks:** [FW-P02](#fw-p02), [FW-P06](#fw-p06), [FW-P07](#fw-p07)

**Experiment and reusable handoff:** Tempo/meter/beat state, Start/Stop/Continue/seek and external-clock conversion fixture.

**Acceptance / finish:** Exact frame/tick reference, clock loss and jump semantics; independent audio timeline preserved; max input events declared.

**Reuse leads (inspect first):** R03, R47, R160; shared product behavior.

### FW-P08 — Build the independent reference synth

<a id="fw-p08"></a>

**Target:** [P08](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p08) · **Owner suggestion:** `dsp-vm` · **Size:** M · **Resource:** offline · **Wave:** 2

**Requires:** [FW-E02-MEM](#fw-e02-mem), [FW-E08](#fw-e08)  
**Helpful:** [FW-T02](#fw-t02), [FW-T02-AUDIT](#fw-t02-audit), [FW-L02](#fw-l02)  
**Directly unlocks:** [FW-P09](#fw-p09), [FW-P10](#fw-p10), [FW-P12](#fw-p12), [FW-P13](#fw-p13), [FW-G01](#fw-g01)

**Experiment and reusable handoff:** Reusable oscillator/envelope/filter kernels and standalone PB module with local voice state.

**Acceptance / finish:** 32 samples/call, note/release, maximum voices/events and boundary vectors; no rack/storage/UI; report code/state and compile target fixture.

**Reuse leads (inspect first):** R16, R17, R132, R159; synth-engine.

### FW-P17 — Prove PCM conversion and resampling primitives

<a id="fw-p17"></a>

**Target:** [P17](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p17) · **Owner suggestion:** `dsp-vm` · **Size:** M · **Resource:** offline · **Wave:** 2

**Requires:** [FW-E08](#fw-e08), [FW-E02-MEM](#fw-e02-mem)  
**Helpful:** [FW-HAL-AUDIO](#fw-hal-audio)  
**Directly unlocks:** [FW-P11](#fw-p11), [FW-P12](#fw-p12), [FW-P14](#fw-p14), [FW-L07](#fw-l07)

**Experiment and reusable handoff:** Portable PCM16/24 conversion, bounded ratio/interpolation library and PB entry.

**Acceptance / finish:** Golden format, phase, pitch/rate and edge tests; max source frames per 32 output frames; no source file dependency.

**Reuse leads (inspect first):** R12, R14 sampler, R161.

### FW-P18 — Separate PB metering from bounded analysis work

<a id="fw-p18"></a>

**Target:** [P18](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p18) · **Owner suggestion:** `probe-hub` · **Size:** M · **Resource:** offline · **Wave:** 2

**Requires:** [FW-E02-MEM](#fw-e02-mem), [FW-E08](#fw-e08)  
**Helpful:** [FW-E07](#fw-e07), [FW-P03](#fw-p03), [FW-HAL-PIXEL](#fw-hal-pixel)  
**Directly unlocks:** None

**Experiment and reusable handoff:** PB test-source/meter and RR incremental analysis fixture.

**Acceptance / finish:** Impulse/sweep/peak/RMS golden vectors; FFT/window analysis if selected runs in bounded chunks; no unbounded PB spectrum.

**Reuse leads (inspect first):** R26, R97, digital acoustic fixtures.

### FW-P21 — Capture and replay a bounded SRAM tape loop

<a id="fw-p21"></a>

**Target:** [P21](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p21) · **Owner suggestion:** `sequencer` · **Size:** M · **Resource:** offline · **Wave:** 2

**Requires:** [FW-E02-MEM](#fw-e02-mem), [FW-E02-CLOCK](#fw-e02-clock)  
**Helpful:** [FW-P24](#fw-p24), [FW-P03](#fw-p03), [FW-L08](#fw-l08), [FW-P05](#fw-p05)  
**Directly unlocks:** None

**Experiment and reusable handoff:** PB capture/loop/overdub processor with memory-backed take interface.

**Acceptance / finish:** Exact capture/play/overdub and undo boundary; wrap and underflow; no disk wait; disk-backed mode tested later with P24.

**Reuse leads (inspect first):** R15, R141, R160.

### FW-P22 — Map MIDI to normalized CV/gate and back

<a id="fw-p22"></a>

**Target:** [P22](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p22) · **Owner suggestion:** `dsp-vm` · **Size:** M · **Resource:** offline · **Wave:** 2

**Requires:** [FW-HAL-CONTROL](#fw-hal-control), [FW-HAL-COMM](#fw-hal-comm), [FW-E02-MEM](#fw-e02-mem)  
**Helpful:** [FW-P01](#fw-p01), [FW-P05](#fw-p05)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Musical pitch/gate/clock mapping module, calibrated adapter fixture.

**Acceptance / finish:** 1 V/octave logical mapping, gate/trigger/release and range fixtures; no claim of electrical calibration until separate hardware test.

**Reuse leads (inspect first):** CV/Gate design and evidence register.

### FW-T02-LINK — Link immutable and mutable-binding native images offline

<a id="fw-t02-link"></a>

**Target:** [Foundation split](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/architecture/08-module-execution-and-timing.md) · **Owner suggestion:** `dsp-vm` · **Size:** M · **Resource:** offline · **Wave:** 2

**Requires:** [FW-T02](#fw-t02)  
**Helpful:** [FW-E02-MEM](#fw-e02-mem), [FW-T01](#fw-t01)  
**Directly unlocks:** [FW-T02-AUDIT](#fw-t02-audit), [FW-E02-LOAD](#fw-e02-load), [FW-T03](#fw-t03), [FW-P20](#fw-p20)

**Experiment and reusable handoff:** Offline linker/packer for explicit copy/zero/bind records, direct/context profiles, small cyclic imports and SRAM port table.

**Acceptance / finish:** Relocations and Thumb addresses verified against ELF; same package at two placements; cyclic symbols link; initialization order checked separately; mutable port change needs no relink.

**Reuse leads (inspect first):** R17, R35/R36, R132; ELF/ABI chapter.

### FW-Q06 — Qualify one physical panel adapter without a musical UI

<a id="fw-q06"></a>

**Target:** [Physical qualification](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/architecture/08-module-execution-and-timing.md) · **Owner suggestion:** `probe-hub` · **Size:** M · **Resource:** bench (conditional) · **Wave:** 2

**Requires:** [FW-HAL-CONTROL](#fw-hal-control), [FW-HAL-PIXEL](#fw-hal-pixel)  
**Helpful:** [FW-I03](#fw-i03), [FW-I07](#fw-i07), [FW-I08](#fw-i08), [FW-E03](#fw-e03)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Physical button/encoder and selected OLED/RGB/LCD adapter test, normalized events and pixel captures.

**Acceptance / finish:** Known input gestures and pixel frames match virtual fixture; record electrical/pin conflicts and refresh/IRQ cost; no claim for unfitted variants.

**Reuse leads (inspect first):** R162 wiring, R95 peripheral map, UI boards.

### FW-E02-LOAD — Load and initialize a prepared image

<a id="fw-e02-load"></a>

**Target:** [Foundation split](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/architecture/08-module-execution-and-timing.md) · **Owner suggestion:** `stack-boot` · **Size:** M · **Resource:** offline · **Wave:** 3

**Requires:** [FW-E02-MEM](#fw-e02-mem), [FW-T02-LINK](#fw-t02-link)  
**Helpful:** [FW-E01](#fw-e01), [FW-E02](#fw-e02)  
**Directly unlocks:** [FW-T04](#fw-t04), [FW-E09](#fw-e09), [FW-E05](#fw-e05), [FW-Q09](#fw-q09), [FW-G01](#fw-g01)

**Experiment and reusable handoff:** Portable loader executing explicit copy/zero/bind/init/connect/start plan; actual target byte fixture via emulation.

**Acceptance / finish:** Two placements, writable state, BSS zero, shared imports and context lifecycle correct; wrong ABI/overlap rejected; no runtime linker or dependency solver.

**Reuse leads (inspect first):** R17, R35/R36; native ABI and deployment chapters.

### FW-E06 — Replicate shared windows over a virtual TDM link

<a id="fw-e06"></a>

**Target:** [E06](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#e06) · **Owner suggestion:** `audio-buffers` · **Size:** M · **Resource:** offline · **Wave:** 3

**Requires:** [FW-E02-MEM](#fw-e02-mem), [FW-E02-CLOCK](#fw-e02-clock), [FW-HAL-AUDIO](#fw-hal-audio)  
**Helpful:** [FW-E04](#fw-e04), [FW-E07](#fw-e07)  
**Directly unlocks:** [FW-Q08](#fw-q08), [FW-G02](#fw-g02)

**Experiment and reusable handoff:** Typed remote-buffer codec, slot/channel/epoch mapping and virtual wire.

**Acceptance / finish:** Correct local receive windows and future lead under injected skew/late data; no remote pointer or mandatory global barrier; timed MIDI/values/audio traces.

**Reuse leads (inspect first):** R02, R21, R109, R120, R122, R143.

### FW-HAL-STORAGE — Validate an asynchronous storage and transfer HAL

<a id="fw-hal-storage"></a>

**Target:** [HAL contract](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/06-hal-device-families.md) · **Owner suggestion:** `object-store` · **Size:** M · **Resource:** offline · **Wave:** 3

**Requires:** [FW-E02-ASYNC](#fw-e02-async)  
**Helpful:** [FW-E02-MEM](#fw-e02-mem)  
**Directly unlocks:** [FW-L06](#fw-l06), [FW-P24](#fw-p24), [FW-Q07](#fw-q07), [FW-G01](#fw-g01)

**Experiment and reusable handoff:** Memory/file backend with injected stall, read/write/copy/stream completions, SRAM/PSRAM/flash model.

**Acceptance / finish:** Exact bytes and ranges, READY separate from requested, bounded submit/step, errors, write drain and simulated removal; no storage wait in PB.

**Reuse leads (inspect first):** R103, R138, R140, R161.

### FW-I05 — Map normalized HID to musical controls

<a id="fw-i05"></a>

**Target:** [I05](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#i05) · **Owner suggestion:** `apc-emulator` · **Size:** M · **Resource:** offline · **Wave:** 3

**Requires:** [FW-HAL-CONTROL](#fw-hal-control), [FW-L02](#fw-l02)  
**Helpful:** [FW-P04](#fw-p04), [FW-I09](#fw-i09)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Mouse/touchpad/keyboard/gamepad to values/MIDI mapper.

**Acceptance / finish:** Relative/absolute axes, scaling/dead zone/center/release, bounded updates; smoothing separate or bounded; no HID descriptor parsing in musical layer.

**Reuse leads (inspect first):** HID requirement; browser virtual controls.

### FW-L03 — Prove applied-state and action dispatch independent of UI

<a id="fw-l03"></a>

**Target:** [L03](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#l03) · **Owner suggestion:** `virtual-rig` · **Size:** M · **Resource:** offline · **Wave:** 3

**Requires:** [FW-T05](#fw-t05), [FW-E02-ASYNC](#fw-e02-async)  
**Helpful:** [FW-L01](#fw-l01), [FW-L02](#fw-l02)  
**Directly unlocks:** [FW-L08](#fw-l08), [FW-P23](#fw-p23), [FW-I01](#fw-i01), [FW-I02](#fw-i02), [FW-I06](#fw-i06), [FW-I07](#fw-i07), [FW-I09](#fw-i09), [FW-I10](#fw-i10), [FW-I11](#fw-i11)

**Experiment and reusable handoff:** Action registry, request/result/revision interface, stub action providers.

**Acceptance / finish:** Two clients get actual applied state; stale/duplicate request behavior explicit; reconnect does not replay; bounded dispatch or queued work.

**Reuse leads (inspect first):** R158, R167, R178, R182.

### FW-L07 — Prepare media using bounded/offline parsers

<a id="fw-l07"></a>

**Target:** [L07](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#l07) · **Owner suggestion:** `mmedia` · **Size:** M · **Resource:** offline · **Wave:** 3

**Requires:** [FW-T05](#fw-t05), [FW-P17](#fw-p17)  
**Helpful:** [FW-L06](#fw-l06), [FW-L04](#fw-l04)  
**Directly unlocks:** [FW-L05](#fw-l05)

**Experiment and reusable handoff:** SF2/loose DS metadata subset, WAV/PCM and MIDI file codecs, prepared asset/event outputs.

**Acceptance / finish:** Golden and malformed files, explicit unsupported format reporting; incremental steps or offline-only parser; no PB parsing.

**Reuse leads (inspect first):** R12, R134, R161, R179; mMedia.

### FW-P02 — Generate timed MIDI independently of a song

<a id="fw-p02"></a>

**Target:** [P02](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p02) · **Owner suggestion:** `sequencer` · **Size:** M · **Resource:** offline · **Wave:** 3

**Requires:** [FW-E02-MEM](#fw-e02-mem), [FW-E02-CLOCK](#fw-e02-clock), [FW-P05](#fw-p05)  
**Helpful:** [FW-P01](#fw-p01), [FW-L02](#fw-l02)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Arp, autonomous generator and delayed repeats using bounded pending-event state.

**Acceptance / finish:** Known held chord, tempo/clock input, idle autonomous output, releases and queue maximum; no need for sequencer editor.

**Reuse leads (inspect first):** R03/R04, P85 arp notes, sequencer scope.

### FW-P06 — Play prepared score/automation windows only

<a id="fw-p06"></a>

**Target:** [P06](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p06) · **Owner suggestion:** `sequencer` · **Size:** M · **Resource:** offline · **Wave:** 3

**Requires:** [FW-E02-MEM](#fw-e02-mem), [FW-P05](#fw-p05)  
**Helpful:** [FW-L04](#fw-l04), [FW-P24](#fw-p24), [FW-P12](#fw-p12)  
**Directly unlocks:** [FW-L04](#fw-l04)

**Experiment and reusable handoff:** Bounded PB sequencer player, cue/window and metronome fixture.

**Acceptance / finish:** Golden looping/jump/scene/action traces, maximum events/block; no file parse or edit on PB; explicit invalid/empty window behavior.

**Reuse leads (inspect first):** R04, R47, R160; jump/stop agreement.

### FW-P07 — Capture retrospective MIDI history independently

<a id="fw-p07"></a>

**Target:** [P07](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p07) · **Owner suggestion:** `sequencer` · **Size:** M · **Resource:** offline · **Wave:** 3

**Requires:** [FW-E02-MEM](#fw-e02-mem), [FW-P05](#fw-p05)  
**Helpful:** [FW-L04](#fw-l04), [FW-L08](#fw-l08)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Circular history and opening-state/Keep 8 extraction fixture.

**Acceptance / finish:** Wrap, variable bars, held state, capture/replay; bounded PB writes and extraction outside playback.

**Reuse leads (inspect first):** R92, R160.

### FW-P09 — Build the native FM voice as an independent provider

<a id="fw-p09"></a>

**Target:** [P09](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p09) · **Owner suggestion:** `dsp-vm` · **Size:** M · **Resource:** offline · **Wave:** 3

**Requires:** [FW-E08](#fw-e08), [FW-P08](#fw-p08)  
**Helpful:** [FW-T02-AUDIT](#fw-t02-audit), [FW-P04](#fw-p04), [FW-L05](#fw-l05)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Two-operator and selected six-operator FM/PM kernel variants, SRAM table/state and test vectors.

**Acceptance / finish:** Phase/envelope/reference output, max voices/algorithms, actual ARM instruction trace and object sizes; no rack dependency.

**Reuse leads (inspect first):** R16, R35, R132/R159.

### FW-P10 — Build bounded additive/formant synthesis

<a id="fw-p10"></a>

**Target:** [P10](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p10) · **Owner suggestion:** `dsp-vm` · **Size:** M · **Resource:** offline · **Wave:** 3

**Requires:** [FW-E08](#fw-e08), [FW-P08](#fw-p08)  
**Helpful:** [FW-P04](#fw-p04), [FW-L05](#fw-l05)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Partial-count-limited generator, harmonic/formant profiles and test vectors.

**Acceptance / finish:** Spectral and phase fixtures, bound maximum partials/voices and report memory/time estimate; no unbounded spectral work.

**Reuse leads (inspect first):** v1 synthesis research; retired synth-engine.

### FW-P11 — Play prepared SRAM samples without storage

<a id="fw-p11"></a>

**Target:** [P11](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p11) · **Owner suggestion:** `dsp-vm` · **Size:** M · **Resource:** offline · **Wave:** 3

**Requires:** [FW-P17](#fw-p17), [FW-E02-MEM](#fw-e02-mem), [FW-E08](#fw-e08)  
**Helpful:** [FW-P24](#fw-p24), [FW-L05](#fw-l05), [FW-L07](#fw-l07), [FW-P13](#fw-p13)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Sample/GM-zone player, bounded voice slots and prepared memory-bank fixture.

**Acceptance / finish:** Root/pitch/layers/loops/releases and missing-ready range; no FS or prefetch dependency for preloaded mode; streaming remains separate.

**Reuse leads (inspect first):** R12, R14, R132, R159, R161.

### FW-P12 — Build one bounded drum/kit processor

<a id="fw-p12"></a>

**Target:** [P12](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p12) · **Owner suggestion:** `dsp-vm` · **Size:** M · **Resource:** offline · **Wave:** 3

**Requires:** [FW-P08](#fw-p08), [FW-P17](#fw-p17)  
**Helpful:** [FW-P11](#fw-p11), [FW-L05](#fw-l05), [FW-P06](#fw-p06)  
**Directly unlocks:** None

**Experiment and reusable handoff:** GM percussion mapping and sampled/synthetic hit provider.

**Acceptance / finish:** Choke, trim, note mapping, repeatable seeds and max simultaneous hits; memory-backed kit, no storage/UI.

**Reuse leads (inspect first):** Crossing R159/R178; R128 drums.

### FW-P13 — Share voices and layers through an explicit provider interface

<a id="fw-p13"></a>

**Target:** [P13](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p13) · **Owner suggestion:** `dsp-vm` · **Size:** M · **Resource:** offline · **Wave:** 3

**Requires:** [FW-P08](#fw-p08), [FW-E02-MEM](#fw-e02-mem)  
**Helpful:** [FW-P09](#fw-p09), [FW-P11](#fw-p11), [FW-P12](#fw-p12), [FW-P03](#fw-p03), [FW-L05](#fw-l05)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Optional instrument rack, voice allocation/steal and layering interface with dummy and one real provider.

**Acceptance / finish:** Shared code/multiple state instances, release/tails, bounded voices and activation; standalone P08 still works without P13.

**Reuse leads (inspect first):** R148, R159; shared native kernel evidence.

### FW-P14 — Prove bounded delay and modulated delay family

<a id="fw-p14"></a>

**Target:** [P14](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p14) · **Owner suggestion:** `dsp-vm` · **Size:** M · **Resource:** offline · **Wave:** 3

**Requires:** [FW-E02-MEM](#fw-e02-mem), [FW-E08](#fw-e08), [FW-P17](#fw-p17)  
**Helpful:** [FW-P04](#fw-p04), [FW-L02](#fw-l02)  
**Directly unlocks:** [FW-P15](#fw-p15)

**Experiment and reusable handoff:** Delay ring/taps, feedback/interpolation and chorus/flanger variants.

**Acceptance / finish:** Impulse, feedback wrap/tails, delay-time changes and max history; baseline PB accesses internal SRAM only.

**Reuse leads (inspect first):** R02, R15, R159; audio buffer labs.

### FW-P16 — Prove amplitude, nonlinear and dynamics processing

<a id="fw-p16"></a>

**Target:** [P16](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p16) · **Owner suggestion:** `dsp-vm` · **Size:** M · **Resource:** offline · **Wave:** 3

**Requires:** [FW-E08](#fw-e08), [FW-P04](#fw-p04)  
**Helpful:** [FW-P03](#fw-p03), [FW-L02](#fw-l02)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Tremolo/ring/waveshaping/drive and representative dynamics kernel fixtures.

**Acceptance / finish:** Known transfer curves, attack/release/limit bounds, saturation and silence; measure selected algorithms separately.

**Reuse leads (inspect first):** R128, R159, DSP-VM scope.

### FW-T02-AUDIT — Audit bounded generated machine-code paths in an emulator

<a id="fw-t02-audit"></a>

**Target:** [Foundation split](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/architecture/08-module-execution-and-timing.md) · **Owner suggestion:** `dsp-vm` · **Size:** L · **Resource:** offline · **Wave:** 3

**Requires:** [FW-T02-LINK](#fw-t02-link)  
**Helpful:** [FW-E08](#fw-e08)  
**Directly unlocks:** [FW-T03-TIME](#fw-t03-time), [FW-P19](#fw-p19), [FW-P20](#fw-p20), [FW-Q01](#fw-q01)

**Experiment and reusable handoff:** Target ARM instruction/memory trace, loop/call/workload bound checker, offline instruction cap, browser-compatible path and report schema.

**Acceptance / finish:** Known bounded test accepted, unbounded loop/recursion/unknown target/flash PB reference rejected or unqualified; instruction counts reproducible; separate measured max from justified cycle bound; verify emulator target coverage.

**Reuse leads (inspect first):** R35 Unicorn instruction counts; R159; rp2040js/unicorn.js references.

### FW-T03 — Allocate memory and physical resources offline

<a id="fw-t03"></a>

**Target:** [T03](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#t03) · **Owner suggestion:** `stack-boot` · **Size:** M · **Resource:** offline · **Wave:** 3

**Requires:** [FW-T01](#fw-t01), [FW-T02-LINK](#fw-t02-link)  
**Helpful:** [FW-E04](#fw-e04), [FW-E02-MEM](#fw-e02-mem)  
**Directly unlocks:** [FW-T03-TIME](#fw-t03-time)

**Experiment and reusable handoff:** Profile/resource allocator, dependency closure and per-node deployment-plan builder.

**Acceptance / finish:** Detect memory overlap, GPIO/PIO/DMA and missing-provider conflicts; distinct memory profiles from same package; emit explicit placements; no device-side planner.

**Reuse leads (inspect first):** R23, R123, R17/R35; architecture build chapter.

### FW-E05 — Prepare SWD deployment to three flashless workers without live hardware

<a id="fw-e05"></a>

**Target:** [E05](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#e05) · **Owner suggestion:** `stack-boot` · **Size:** M · **Resource:** offline · **Wave:** 4

**Requires:** [FW-E02-LOAD](#fw-e02-load), [FW-E04](#fw-e04), [FW-E01](#fw-e01)  
**Helpful:** [FW-E06](#fw-e06), [FW-E09](#fw-e09)  
**Directly unlocks:** [FW-Q09](#fw-q09), [FW-G02](#fw-g02)

**Experiment and reusable handoff:** Controller/worker commissioning state machine, virtual SWD adapter, per-node load/start plan fixture.

**Acceptance / finish:** Halt/reset, copy/zero/init/start three simulated workers; failed worker stays invalid; unaffected node isolation; SWD not runtime data plane.

**Reuse leads (inspect first):** R123, R126, R44; flashless compute architecture.

### FW-E09 — Prove performance selection as an explicit lifecycle

<a id="fw-e09"></a>

**Target:** [E09](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#e09) · **Owner suggestion:** `stack-boot` · **Size:** M · **Resource:** offline · **Wave:** 4

**Requires:** [FW-E02-LOAD](#fw-e02-load), [FW-E02](#fw-e02)  
**Helpful:** [FW-E01](#fw-e01), [FW-L06](#fw-l06), [FW-L05](#fw-l05), [FW-E03](#fw-e03)  
**Directly unlocks:** [FW-G01](#fw-g01)

**Experiment and reusable handoff:** Callable select/stop/load/init/ready/start manager, memory-backed installed plan catalog.

**Acceptance / finish:** Switch two prepared plans without runtime linking; wrong/missing plan produces explicit result; stopped transition and epoch correct; code not overwritten live.

**Reuse leads (inspect first):** R44, R123, R184; deployment chapter.

### FW-I01 — Drive the APC surface through typed actions

<a id="fw-i01"></a>

**Target:** [I01](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#i01) · **Owner suggestion:** `apc-emulator` · **Size:** M · **Resource:** offline · **Wave:** 4

**Requires:** [FW-HAL-COMM](#fw-hal-comm), [FW-L03](#fw-l03)  
**Helpful:** [FW-L01](#fw-l01), [FW-L02](#fw-l02), [FW-P06](#fw-p06), [FW-I04](#fw-i04), [FW-E04](#fw-e04)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Portable APC key/panel interpreter and feedback projection, virtual device trace.

**Acceptance / finish:** Separate key/panel cables, 40 pads/knobs/modifiers, bounded dispatch, applied feedback; no direct synth call; physical device optional.

**Reuse leads (inspect first):** R09, R20, R157.

### FW-I02 — Port P85 Wrap to the same action/buffer contracts

<a id="fw-i02"></a>

**Target:** [I02](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#i02) · **Owner suggestion:** `p85-wrap` · **Size:** M · **Resource:** offline · **Wave:** 4

**Requires:** [FW-HAL-COMM](#fw-hal-comm), [FW-L03](#fw-l03)  
**Helpful:** [FW-P01](#fw-p01), [FW-P02](#fw-p02), [FW-P06](#fw-p06), [FW-P12](#fw-p12), [FW-I04](#fw-i04), [FW-L05](#fw-l05)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Keyboard/pedal gesture and profile interpreter with existing command chart and fake action sink.

**Acceptance / finish:** 25–88 key traces, playable middle, split and pedal commands, preset/arp/drum actions; scoped releases and preserved intended behavior.

**Reuse leads (inspect first):** R152–R156, P85 Wrap brief and original chart.

### FW-I06 — Expose one applied session to remote/local views

<a id="fw-i06"></a>

**Target:** [I06](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#i06) · **Owner suggestion:** `virtual-rig` · **Size:** M · **Resource:** offline · **Wave:** 4

**Requires:** [FW-L03](#fw-l03), [FW-HAL-COMM](#fw-hal-comm)  
**Helpful:** [FW-P23](#fw-p23), [FW-L05](#fw-l05), [FW-L08](#fw-l08), [FW-T04](#fw-t04)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Portable remote surface adapter and two virtual views.

**Acceptance / finish:** Independent navigation, same applied state and ordered intents, reconnect no replay, bounded polling; transport can be stubbed.

**Reuse leads (inspect first):** R10/R11, R167, R178, R182.

### FW-I07 — Use the LCD HAT as a portable interaction surface

<a id="fw-i07"></a>

**Target:** [I07](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#i07) · **Owner suggestion:** `probe-hub` · **Size:** M · **Resource:** offline · **Wave:** 4

**Requires:** [FW-HAL-CONTROL](#fw-hal-control), [FW-HAL-PIXEL](#fw-hal-pixel), [FW-L03](#fw-l03)  
**Helpful:** [FW-I03](#fw-i03), [FW-P06](#fw-p06), [FW-L04](#fw-l04), [FW-L05](#fw-l05)  
**Directly unlocks:** None

**Experiment and reusable handoff:** RGB565 controller/renderer and button/stick action fixture.

**Acceptance / finish:** 240x240 golden frames, navigation/step gestures and action feedback; no SPI/GPIO in module; hardware adapter separate.

**Reuse leads (inspect first):** R162, HAT wiring and model.

### FW-I09 — Learn and replay bounded control mappings/macros

<a id="fw-i09"></a>

**Target:** [I09](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#i09) · **Owner suggestion:** `lua-runtime` · **Size:** M · **Resource:** offline · **Wave:** 4

**Requires:** [FW-L02](#fw-l02), [FW-L03](#fw-l03), [FW-HAL-CONTROL](#fw-hal-control)  
**Helpful:** [FW-L08](#fw-l08), [FW-I11](#fw-i11), [FW-P04](#fw-p04)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Typed mapping/learn and ordered macro service with fixture actions.

**Acceptance / finish:** Learn, range/takeover, recall and bounded step; macro action order and applied feedback explicit; no Lua needed for fixed mapping.

**Reuse leads (inspect first):** R129, R118, Lua/Shared Values briefs.

### FW-I11 — Prove bounded Lua console slices and native bindings

<a id="fw-i11"></a>

**Target:** [I11](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#i11) · **Owner suggestion:** `lua-runtime` · **Size:** L · **Resource:** offline · **Wave:** 4

**Requires:** [FW-HAL-COMM](#fw-hal-comm), [FW-E02-ASYNC](#fw-e02-async), [FW-L03](#fw-l03)  
**Helpful:** [FW-L01](#fw-l01), [FW-L02](#fw-l02), [FW-L06](#fw-l06), [FW-E07](#fw-e07), [FW-T02-AUDIT](#fw-t02-audit)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Optional interpreter library, RX/TX adapter, cooperative slice/GC/heap/binding policy and unload fixture.

**Acceptance / finish:** Infinite loop/large allocation/slow native call handled by bounded step or rejected outside performance; BUSY and completion; interpreter unload leaves prepared music running; if no defensible bound report offline-only.

**Reuse leads (inspect first):** R07, R43, R118, R129; Crossing size report.

### FW-L04 — Edit and prepare sequencer data without blocking playback

<a id="fw-l04"></a>

**Target:** [L04](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#l04) · **Owner suggestion:** `sequencer` · **Size:** M · **Resource:** offline · **Wave:** 4

**Requires:** [FW-P06](#fw-p06), [FW-E02-ASYNC](#fw-e02-async)  
**Helpful:** [FW-P07](#fw-p07), [FW-L06](#fw-l06), [FW-L07](#fw-l07), [FW-P24](#fw-p24)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Score/scene/pattern and recording/edit/undo library, future-window producer.

**Acceptance / finish:** Edit revision while player reads old valid window; sorted events and explicit cue semantics; bounded callable/continuation; record/export exact event data.

**Reuse leads (inspect first):** R04, R92, R160; shared score contracts.

### FW-L05 — Select prepared assets and instruments by stable identity

<a id="fw-l05"></a>

**Target:** [L05](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#l05) · **Owner suggestion:** `mmedia` · **Size:** M · **Resource:** offline · **Wave:** 4

**Requires:** [FW-T05](#fw-t05), [FW-L07](#fw-l07)  
**Helpful:** [FW-L06](#fw-l06), [FW-P24](#fw-p24), [FW-P11](#fw-p11), [FW-E09](#fw-e09)  
**Directly unlocks:** [FW-I10](#fw-i10)

**Experiment and reusable handoff:** Catalog/program API with fixture sample bank and prepared module IDs.

**Acceptance / finish:** Candidate vs active selection, missing asset, generation and readiness; bounded requests and no dependency on full instrument rack.

**Reuse leads (inspect first):** R132, R134, R136, R161, R179.

### FW-L06 — Prove portable VFS/object handles

<a id="fw-l06"></a>

**Target:** [L06](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#l06) · **Owner suggestion:** `object-store` · **Size:** M · **Resource:** offline · **Wave:** 4

**Requires:** [FW-HAL-STORAGE](#fw-hal-storage)  
**Helpful:** [FW-E07](#fw-e07)  
**Directly unlocks:** [FW-L08](#fw-l08)

**Experiment and reusable handoff:** Callable open/read/write/range/replace wrappers using async storage backend.

**Acceptance / finish:** Handle generation and lifetime, full queue, missing media, range and completion fixtures; no synchronous file operation in a PB caller.

**Reuse leads (inspect first):** R138 API, R161, object-store.

### FW-P15 — Prove one bounded reverb return

<a id="fw-p15"></a>

**Target:** [P15](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p15) · **Owner suggestion:** `dsp-vm` · **Size:** M · **Resource:** offline · **Wave:** 4

**Requires:** [FW-E08](#fw-e08), [FW-P14](#fw-p14)  
**Helpful:** [FW-P03](#fw-p03), [FW-L01](#fw-l01), [FW-L02](#fw-l02)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Reusable reverb kernel and prepared SRAM state/return interface.

**Acceptance / finish:** Impulse/decay, retained tails, bounded work and memory; shared return independent of graph editor.

**Reuse leads (inspect first):** R159 and effect scope.

### FW-P19 — Qualify optional VM/MSP execution, not a mandatory interpreter

<a id="fw-p19"></a>

**Target:** [P19](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p19) · **Owner suggestion:** `dsp-vm` · **Size:** M · **Resource:** offline · **Wave:** 4

**Requires:** [FW-T02-AUDIT](#fw-t02-audit), [FW-E08](#fw-e08)  
**Helpful:** [FW-P01](#fw-p01), [FW-P20](#fw-p20)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Restricted bytecode validator and bounded interpreter fixture with mixed event inputs.

**Acceptance / finish:** Instruction/event/state caps, reject unbounded bytecode; parity vs native where feasible; admit PB only with justified bound, otherwise mark unsupported/offline.

**Reuse leads (inspect first):** R16/R35/R159, existing MSP assembler.

### FW-P20 — Compile a custom mixed-I/O native module

<a id="fw-p20"></a>

**Target:** [P20](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p20) · **Owner suggestion:** `dsp-vm` · **Size:** M · **Resource:** offline · **Wave:** 4

**Requires:** [FW-T02-LINK](#fw-t02-link), [FW-T02-AUDIT](#fw-t02-audit), [FW-E02-MEM](#fw-e02-mem)  
**Helpful:** [FW-E02-LOAD](#fw-e02-load), [FW-P01](#fw-p01), [FW-P04](#fw-p04)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Extension SDK example with MIDI, PCM, values and optional bounded request call.

**Acceptance / finish:** Actual linked target bytes, two placements/contexts, mixed input/output golden trace and call-closure audit; browser compilation path or explicit backend gap.

**Reuse leads (inspect first):** R17, R35, R159; Faust/toolchain references.

### FW-P23 — Coordinate a network session as a bounded service

<a id="fw-p23"></a>

**Target:** [P23](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p23) · **Owner suggestion:** `virtual-rig` · **Size:** M · **Resource:** offline · **Wave:** 4

**Requires:** [FW-L03](#fw-l03), [FW-HAL-COMM](#fw-hal-comm)  
**Helpful:** [FW-E04](#fw-e04), [FW-E07](#fw-e07), [FW-L08](#fw-l08)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Local fake-peer transport adapter and ordered action/reconnect RR state machine.

**Acceptance / finish:** Delay/drop/duplicate/reconnect fixture, independent local audio, bounded step and queue; no network needed for local player.

**Reuse leads (inspect first):** R10/R11, R167, R182.

### FW-P24 — Prove autonomous prefetch and drain as a bounded service

<a id="fw-p24"></a>

**Target:** [P24](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#p24) · **Owner suggestion:** `object-store` · **Size:** M · **Resource:** offline · **Wave:** 4

**Requires:** [FW-E02-ASYNC](#fw-e02-async), [FW-HAL-STORAGE](#fw-hal-storage)  
**Helpful:** [FW-L06](#fw-l06), [FW-E02](#fw-e02)  
**Directly unlocks:** [FW-Q07](#fw-q07), [FW-G01](#fw-g01)

**Experiment and reusable handoff:** Stream state machine, watermarks and planned SRAM staging; generic memory source plus named-file adapter fixture.

**Acceptance / finish:** Injected 0–40 ms and longer stalls, wrap, seek, bounded service steps, defined underflow, measured queue/lead requirements; no block wait; RR deferral model.

**Reuse leads (inspect first):** R138, R140, R161; prefetch experiments.

### FW-T03-TIME — Validate temporal admission offline

<a id="fw-t03-time"></a>

**Target:** [Foundation split](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/architecture/08-module-execution-and-timing.md) · **Owner suggestion:** `virtual-rig` · **Size:** M · **Resource:** offline · **Wave:** 4

**Requires:** [FW-T03](#fw-t03), [FW-T02-AUDIT](#fw-t02-audit), [FW-E02](#fw-e02)  
**Helpful:** [FW-Q01](#fw-q01), [FW-Q02](#fw-q02), [FW-P24](#fw-p24)  
**Directly unlocks:** [FW-T04](#fw-t04)

**Experiment and reusable handoff:** Per-core budget and service-interval validator, timing-profile schema, strict/unqualified report.

**Acceptance / finish:** Accept synthetic bounded 32-frame profile; reject oversubscription, unbounded callees, invalid memory path, missing interference bound and insufficient service lead; no synthetic result claimed physical.

**Reuse leads (inspect first):** R16, R35; timing chapter and existing timing explorer.

### FW-Q01 — Calibrate instruction-path cost in internal SRAM

<a id="fw-q01"></a>

**Target:** [Physical qualification](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/architecture/08-module-execution-and-timing.md) · **Owner suggestion:** `probe-hub` · **Size:** M · **Resource:** rp2350 (conditional) · **Wave:** 4

**Requires:** [FW-T02-AUDIT](#fw-t02-audit)  
**Helpful:** [FW-E08](#fw-e08), [FW-E07](#fw-e07)  
**Directly unlocks:** [FW-Q02](#fw-q02), [FW-Q03](#fw-q03), [FW-Q04](#fw-q04), [FW-Q05](#fw-q05), [FW-Q08](#fw-q08), [FW-G03](#fw-g03)

**Experiment and reusable handoff:** Physical microbenchmark harness and target timing profile with opcode/path costs, clock and placement record.

**Acceptance / finish:** Compare actual linked instruction counts and elapsed cycles for ALU/branch/load-store/helpers and worst bounded workload; record observed maxima/assumptions, no WCET proof from samples alone.

**Reuse leads (inspect first):** R16, R33, R35; target profile.

### FW-I10 — Browse and audition prepared library assets

<a id="fw-i10"></a>

**Target:** [I10](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#i10) · **Owner suggestion:** `mmedia` · **Size:** M · **Resource:** offline · **Wave:** 5

**Requires:** [FW-L05](#fw-l05), [FW-L03](#fw-l03)  
**Helpful:** [FW-P11](#fw-p11), [FW-L07](#fw-l07), [FW-L08](#fw-l08), [FW-I08](#fw-i08), [FW-I06](#fw-i06)  
**Directly unlocks:** None

**Experiment and reusable handoff:** mMedia UI/controller using catalog and action interface.

**Acceptance / finish:** Search/page/candidate selection, missing asset, cancel and applied state; audition with compatible stub or P11; bounded target UI step.

**Reuse leads (inspect first):** R134, R136, R179; mMedia.

### FW-L08 — Persist project state and take references transactionally

<a id="fw-l08"></a>

**Target:** [L08](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#l08) · **Owner suggestion:** `object-store` · **Size:** M · **Resource:** offline · **Wave:** 5

**Requires:** [FW-L06](#fw-l06), [FW-L03](#fw-l03)  
**Helpful:** [FW-L04](#fw-l04), [FW-L05](#fw-l05), [FW-P21](#fw-p21), [FW-P24](#fw-p24), [FW-E09](#fw-e09)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Versioned serialization and asynchronous save/recall service.

**Acceptance / finish:** Round-trip snapshots/asset refs, incomplete writes and prior committed take recovery, no blocking caller; restore prepared state separately.

**Reuse leads (inspect first):** R161, R179, R182; common project formats.

### FW-T04 — Demonstrate the browser Workbench with one editable prepared graph

<a id="fw-t04"></a>

**Target:** [T04](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md#t04) · **Owner suggestion:** `virtual-rig` · **Size:** L · **Resource:** offline · **Wave:** 5

**Requires:** [FW-T03-TIME](#fw-t03-time), [FW-E02-LOAD](#fw-e02-load), [FW-T01](#fw-t01)  
**Helpful:** [FW-P08](#fw-p08), [FW-HAL-COMM](#fw-hal-comm), [FW-HAL-AUDIO](#fw-hal-audio)  
**Directly unlocks:** [FW-G01](#fw-g01)

**Experiment and reusable handoff:** Self-contained UI using real portable runner and planner/tool interfaces; module/profile editor, trace and plan export.

**Acceptance / finish:** Edit one route and per-core budget, reject invalid plan, export reproducible image/plan; run offline, compare native/WASM fixture; label emulator and timing evidence correctly.

**Reuse leads (inspect first):** R21, R164, R178, R181; architecture explorer.

### FW-Q02 — Measure SRAM-bank, other-core, IRQ and DMA interference

<a id="fw-q02"></a>

**Target:** [Physical qualification](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/architecture/08-module-execution-and-timing.md) · **Owner suggestion:** `audio-buffers` · **Size:** M · **Resource:** rp2350 (conditional) · **Wave:** 5

**Requires:** [FW-Q01](#fw-q01), [FW-E02-MEM](#fw-e02-mem)  
**Helpful:** [FW-E02](#fw-e02), [FW-E07](#fw-e07)  
**Directly unlocks:** [FW-G03](#fw-g03)

**Experiment and reusable handoff:** Controlled traffic generator, bank/priority/placement matrix and conservative allowance candidates.

**Acceptance / finish:** Same PB workload under idle and declared worst traffic combinations; report residual jitter/misses and safe tested envelope; flash/PSRAM paths as separate comparison, not PB admission.

**Reuse leads (inspect first):** R16 placement matrix; R02/R122 transport; RP2350 bus profile.

### FW-Q03 — Qualify USB device service deadlines on Core 0

<a id="fw-q03"></a>

**Target:** [Physical qualification](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/architecture/08-module-execution-and-timing.md) · **Owner suggestion:** `usb-descriptors` · **Size:** M · **Resource:** rp2350 (conditional) · **Wave:** 5

**Requires:** [FW-HAL-COMM](#fw-hal-comm), [FW-Q01](#fw-q01)  
**Helpful:** [FW-HAL-AUDIO](#fw-hal-audio), [FW-Q02](#fw-q02), [FW-E07](#fw-e07)  
**Directly unlocks:** [FW-G03](#fw-g03)

**Experiment and reusable handoff:** Representative composite device (4 bidirectional MIDI, CDC, MSC; separately selected audio variant), IRQ/task service traces.

**Acceptance / finish:** Enumerate and exchange bounded streams, detach/reattach, active MSC/CDC stress; if audio selected test isochronous lead separately; record actual CPU/service cost with digital PB sink.

**Reuse leads (inspect first):** R84, R122, R143; USB composite specs.

### FW-Q04 — Qualify native/PIO USB host under competing traffic

<a id="fw-q04"></a>

**Target:** [Physical qualification](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/architecture/08-module-execution-and-timing.md) · **Owner suggestion:** `usb-descriptors` · **Size:** M · **Resource:** bench (conditional) · **Wave:** 5

**Requires:** [FW-HAL-COMM](#fw-hal-comm), [FW-HAL-AUDIO](#fw-hal-audio), [FW-Q01](#fw-q01)  
**Helpful:** [FW-Q02](#fw-q02), [FW-Q03](#fw-q03)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Host/hub service adapter and trace of selected MIDI/audio/bulk devices.

**Acceptance / finish:** Actual fitted role/CC/VBUS verified; enumeration/reconnect, bulk stalls, MIDI ordering and optional duplex audio timing; document tested combinations only.

**Reuse leads (inspect first):** R102, R112, R184 offline candidate.

### FW-Q05 — Qualify one physical audio endpoint and its deadlines

<a id="fw-q05"></a>

**Target:** [Physical qualification](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/architecture/08-module-execution-and-timing.md) · **Owner suggestion:** `audio-buffers` · **Size:** M · **Resource:** bench (conditional) · **Wave:** 5

**Requires:** [FW-HAL-AUDIO](#fw-hal-audio), [FW-Q01](#fw-q01)  
**Helpful:** [FW-Q02](#fw-q02), [FW-E06](#fw-e06)  
**Directly unlocks:** None

**Experiment and reusable handoff:** I2S/codec or selected physical digital PCM adapter, clock/slot/DMA trace.

**Acceptance / finish:** Digital loopback/marker and channel alignment, exact block lead and measured service cost; TLV320AIC3101 only if fitted/assigned; no speaker/mic requirement.

**Reuse leads (inspect first):** R02, R122; codec design evidence.

### FW-Q07 — Measure real storage latency and required SRAM ready windows

<a id="fw-q07"></a>

**Target:** [Physical qualification](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/architecture/08-module-execution-and-timing.md) · **Owner suggestion:** `object-store` · **Size:** M · **Resource:** pizero or assigned rp2350 (conditional) · **Wave:** 5

**Requires:** [FW-P24](#fw-p24), [FW-HAL-STORAGE](#fw-hal-storage)  
**Helpful:** [FW-Q02](#fw-q02), [FW-L06](#fw-l06)  
**Directly unlocks:** None

**Experiment and reusable handoff:** SD/USB storage trace, optional fitted PSRAM transfer trace, read/write/prefetch profile.

**Acceptance / finish:** Report service latency distribution/max, simultaneous read/write and stalls, buffer lead and underrun outcomes; no PSRAM hardware claim if absent; compare synthetic stall fixture.

**Reuse leads (inspect first):** R138, R140, R103, R161.

### FW-Q08 — Qualify physical TDM buffer exchange across two nodes

<a id="fw-q08"></a>

**Target:** [Physical qualification](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/architecture/08-module-execution-and-timing.md) · **Owner suggestion:** `audio-buffers` · **Size:** M · **Resource:** bench (conditional) · **Wave:** 5

**Requires:** [FW-E06](#fw-e06), [FW-Q01](#fw-q01)  
**Helpful:** [FW-Q02](#fw-q02), [FW-Q05](#fw-q05)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Actual TDM lane/clock/IRQ/DMA driver trace and local window mapping profile.

**Acceptance / finish:** Digital PCM/MIDI/value markers preserve intended frame and ordering; lead and mixed traffic measured; lost/late events diagnosed; no remote shared pointer.

**Reuse leads (inspect first):** R02, R109, R120, R122.

### FW-Q09 — Qualify SWD boot of a flashless worker

<a id="fw-q09"></a>

**Target:** [Physical qualification](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/architecture/08-module-execution-and-timing.md) · **Owner suggestion:** `stack-boot` · **Size:** M · **Resource:** bench (conditional) · **Wave:** 5

**Requires:** [FW-E05](#fw-e05), [FW-E02-LOAD](#fw-e02-load), [FW-E01](#fw-e01)  
**Helpful:** [FW-Q08](#fw-q08), [FW-Q02](#fw-q02)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Measured controller-to-worker halt/load/verify/start procedure and reusable driver fixture.

**Acceptance / finish:** First prove one worker, then three if fitted/assigned; correct SRAM image, start/ready, failed worker isolation; actual wiring/boot and update route recorded.

**Reuse leads (inspect first):** R123/R126, probe-hub SWD evidence; compute-board design.

### FW-G01 — Validate one representative local performance slice, not the complete firmware

<a id="fw-g01"></a>

**Target:** [Integration gate](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md) · **Owner suggestion:** `virtual-rig` · **Size:** M · **Resource:** offline · **Wave:** 6

**Requires:** [FW-E02](#fw-e02), [FW-E02-LOAD](#fw-e02-load), [FW-E09](#fw-e09), [FW-T04](#fw-t04), [FW-P08](#fw-p08), [FW-L01](#fw-l01), [FW-I03](#fw-i03), [FW-P24](#fw-p24), [FW-HAL-COMM](#fw-hal-comm), [FW-HAL-AUDIO](#fw-hal-audio), [FW-HAL-CONTROL](#fw-hal-control), [FW-HAL-PIXEL](#fw-hal-pixel), [FW-HAL-STORAGE](#fw-hal-storage)  
**Helpful:** [FW-L02](#fw-l02), [FW-E07](#fw-e07)  
**Directly unlocks:** [FW-G02](#fw-g02), [FW-G03](#fw-g03)

**Experiment and reusable handoff:** Small prepared graph with fake MIDI input, reference synth, editable binding, panel feedback and staged asset, real portable runner.

**Acceptance / finish:** End-to-end deterministic 32-frame output and block-boundary patch, one RR prefetch step and bounded callable; synthetic overrun defers RR; swap prepared plan; all five HAL contracts used; independently reusable packages unchanged.

**Reuse leads (inspect first):** R21, R164, R178; current architecture.

### FW-G02 — Validate the same contract across simulated independent nodes

<a id="fw-g02"></a>

**Target:** [Integration gate](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md) · **Owner suggestion:** `virtual-rig` · **Size:** M · **Resource:** offline · **Wave:** 7

**Requires:** [FW-G01](#fw-g01), [FW-E06](#fw-e06), [FW-E05](#fw-e05), [FW-P01](#fw-p01), [FW-P03](#fw-p03)  
**Helpful:** [FW-Q08](#fw-q08), [FW-Q09](#fw-q09), [FW-P06](#fw-p06)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Two/three-node prepared plans and virtual TDM/SWD transport with independent clocks/arenas.

**Acceptance / finish:** Compare local and remote digital traces at declared lead; one affected worker reload; no cross-processor pointer, no global barrier; no full product/UI required.

**Reuse leads (inspect first):** R21, R143, R123, R126.

### FW-G03 — Qualify one selected physical reference schedule with concurrent HAL work

<a id="fw-g03"></a>

**Target:** [Integration gate](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md) · **Owner suggestion:** `probe-hub` · **Size:** M · **Resource:** rp2350 (conditional) · **Wave:** 7

**Requires:** [FW-G01](#fw-g01), [FW-Q01](#fw-q01), [FW-Q02](#fw-q02), [FW-Q03](#fw-q03)  
**Helpful:** [FW-Q04](#fw-q04), [FW-Q05](#fw-q05), [FW-Q07](#fw-q07), [FW-Q08](#fw-q08), [FW-Q09](#fw-q09)  
**Directly unlocks:** None

**Experiment and reusable handoff:** Pinned linked image, actual timing report, digital output trace, core/IRQ/DMA profile and negative admission examples.

**Acceptance / finish:** Measure worst declared voice/event load, PB and RR/IRQ/service interference, forced returning overrun and fault trace; strict admission only with justified upper bounds, otherwise unqualified; no claim of universal firmware timing.

**Reuse leads (inspect first):** R16, R33, R122, R159; timing contract.

## 5. Converting the proposal into the actual queue

After Jill approves the plan or a subset, the coordinator reads live status/history, checks the current PLAN.md and actual prerequisites/owners, allocates new `Rnnn` IDs, translates the `FW-*` edges to actual R IDs, and inserts the approved briefs before the reserved R32 final trial, preserving earlier IDs. Existing work that already produces an equivalent current-contract handoff can replace a proposed round with an explicit evidence link. Use the existing header `## Rnnn | owner | S/M/L | title`, `Requires Rnnn ...` and optional single `Helpful Rnnn ...` line. Use the actual ledger resource convention (offline, bench, rp2350, pizero, etc.) and verify the parser. Regenerate MAP.md via the primary `rounds.py map` and run queue tests. Do not automatically start any round or alter `.runs.jsonl`. The JSON alongside this document contains the proposed graph for coordinator review. The HTML explorer only simulates acceptable handoffs; it is not connected to the live ledger.

## 6. Source register and verification scope

- [Current architecture](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/architecture/README.md)
- [Execution and timing](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/architecture/08-module-execution-and-timing.md)
- [57-unit plan and 90-capability crosswalk](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/07-binary-module-plan.md)
- [Existing evidence and coverage](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/05-evidence.md)
- [Five HAL families](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/06-hal-device-families.md)
- [Dependency and validation map](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/firmware/inventory/04-dependencies.md)
- [Existing experiment plan](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/labs/orchestration/rounds/PLAN.md)
- [Queue operating rules](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/labs/orchestration/rounds/README.md)
- [Target profiles](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/labs/orchestration/rounds/TARGET.md)
- [Labs and ownership](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/labs/README.md)
- [Agent guidance](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/labs/AGENTS.md)
- [Bench reservation and handback](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/labs/environment/BENCH.md)
- [Shared musical behavior](https://github.com/NevynIt/miniMIDI-v2/blob/3a51b7210ce367162545fa09c0f0e715133535c8/docs/one-minimidi.md)

**Plan verification:** 57 unique primary unit IDs; 81 unique proposal IDs; all required/helpful references resolve; dependency graph acyclic; no offline round requires a physical round. Package counts match the pinned catalogue; its 90 logical capabilities are retained. The plan does not demonstrate that every prior lab was completed, that every variant is implemented, or that hardware is available. The final firmware, binary ABI and validated timing profiles remain to be developed.
