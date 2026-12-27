# 08 · Module families, execution and timing contracts

[Architecture](README.md) · [Binary package plan](../inventory/07-binary-module-plan.md) · [Linking](03-native-modules-and-linking.md) · [Workbench](05-build-and-deployment.md) · [Timing explorer](explorer.html#timing)

**Current architecture — 27 December 2026.** This is the intended design, not an implemented or certified hard-real-time runtime. The ABI encoding, measured bounds and example budgets remain implementation work.

## Five functional families

| Family | Responsibility | Typical entries |
| --- | --- | --- |
| Processing | Transform/generate shared data, advance autonomous services | Per Block for musical work; Round Robin for streaming and network progress |
| Interaction | Turn input into musical actions, requests and feedback | Round Robin; Per Block where the selected input path requires it |
| Libraries | Shared callable algorithms, control, configuration and data services | Callable, no autonomous scheduler slot required |
| Engine | Independently developed bootstrap, loader, scheduler, memory, timing and supporting components | Startup, Per Block, RR, Callable, hardware service as appropriate |
| PC Tools | Compile, link, configure, plan, simulate and validate | Host/browser, not embedded jobs |

Functional family, execution mode, binding mode, residency and processor assignment are separate axes. A package can export several kinds of entry. Libraries can be linked statically or loaded as shared native providers. Engine components remain independently developable even when delivered in one image. The [package plan](../inventory/07-binary-module-plan.md) assigns 90 capabilities to 57 proposed development units, not necessarily 57 binaries.

Patchbay, parameter and session control, editing, asset selection, media codecs and persistence are primarily callable libraries. Stream/prefetch and network progress are autonomous Processing jobs. Lua is optional Interaction (console plus interpreter library); its native bindings invoke selected libraries. Performance selection and prepared-image loading are Engine responsibilities.

```mermaid
flowchart TB
 W[PC Tools: topology, compile, link, plan, admit] --> E[Modular Engine: load, schedule, publish]
 subgraph R[Selected packages]
 I[Interaction] --> L[Callable libraries]
 L --> A[Shared buffers, state, requests, completions]
 P[Processing Per Block] <--> A
 J[Processing Round Robin] <--> A
 I <--> A
 end
 E --> P
 E --> J
 E --> I
 A <--> H[HAL: devices, IRQ, DMA, services]
```

## Block-based cooperative execution

A Per Block entry always processes **32 audio frames**, not a fraction of a block. At 48 kHz this is 666.667 microseconds (1,500 blocks/s); at 150 MHz, 100,000 CPU cycles per core. The sample rate and CPU clock are profile inputs. The frame timeline follows the audio/TDM clock.

- **Per Block (PB):** every active admitted job runs once for its assigned block, in the prepared order. Bound maximum voices, channels, events, iterations, outputs, memory and call closure. Zero or more input/output ports; stateful processing is allowed. No skipping an admitted job simply because the previous one consumed its nominal slot.
- **Round Robin (RR):** each core has its own prepared job list; normally one eligible job receives one bounded step per block, then the cursor advances. A larger operation maintains state across turns. No arbitrary thread suspension, preemptive module threading, spin waiting or blocking I/O. Empty/not-ready entries return quickly. Baseline does not require opportunistically filling unused time with extra steps.
- **Callable:** C-callable entries run in the caller's context. All synchronous performance-time calls have conservative duration bounds for their declared workloads, inclusive of transitive callees. A library does not need a slot of its own.
- **Startup/maintenance:** loading, installing flash and unbounded preparation can occur with the affected performance stopped. A bounded request may initiate a transition, but cannot perform an unbounded load within a live callback.

Hardware service work can have its own cadence/deadline. It must not be forced into ordinary RR if its deadline requires dedicated service capacity.

### Per-core budget and overrun

For each core, account for PB job bounds, RR step, required hardware/service work, maximum IRQ interference, scheduler/publication overhead and margin. In cycles:

```text
period_cycles = floor(cpu_hz * 32 / sample_rate)
sum(inclusive_PB_bounds) <= reserved_PB
max(selected_RR_step_bounds) <= reserved_RR
reserved_PB + reserved_RR + mandatory_service_and_IRQ_bound
  + dispatch_and_margin <= period_cycles
```

Also check individual deadlines/release offsets, dependencies, contention, clock drift and service intervals. Do not double-count inclusive callees or the same interference allowance. Bounds refer to the selected final image and workload. If no justified upper bound is available, mark the entry unqualified for strict admission. Development/rehearsal may use explicit estimates.

Illustrative 150 MHz Core 1: PB 60,000 cycles (400 us), RR 30,000 cycles (200 us), overhead/IRQ allowance and reserve 10,000 cycles (66.667 us). No fixed ratio: the user selects per-core allocations and the Workbench validates them.

```mermaid
flowchart LR
 A[Block start: publish stable views] --> B[All admitted PB jobs]
 B --> C{PB within bound and full RR step fits?}
 C -->|yes| D[Run next RR step; advance cursor]
 C -->|no| F[Defer RR; retain cursor]
 D --> G[Next block]
 F --> G
```

Measure actual elapsed time/cycles around entries, outside sample loops. On a returning PB overrun, continue the other admitted PB jobs and defer RR for that block on the affected core. Never take mandatory service/IRQ allowance or deliberately omit later PB jobs. Resume deferred RR at the next eligible turn. This recovery margin is not permission to plan using averages. If total deadline is missed, mark a block fault, preserve monotonic time and apply a configured output/recovery policy. Exact fault thresholds and audio/MIDI recovery remain specification work. A cooperative scheduler cannot forcibly stop a non-returning native entry; watchdog/reset is a separate recovery decision.

With N eligible RR jobs and no deferrals, one turn per block yields a nominal interval N block periods (10 jobs: 6.667 ms at 48 kHz). Include bounded deferrals, waits and queue delay in real service guarantees. Repeated overruns can starve RR; no finite guarantee follows from an unconstrained sequence of deferrals. Streaming, USB/TDM and other deadline-bearing services require admitted cadence and sufficient ready-window lead; reserve dedicated service capacity or reject the configuration if ordinary RR cannot meet it.

## Configurable core allocation and HAL

```mermaid
flowchart TB
 W[Workbench: per-core job and bus plan] --> C0
 W --> C1
 subgraph C0[Core 0: baseline hardware and services]
 Q[Peripheral IRQ / PIO / DMA coordination]
 H[USB, TDM, I2S and storage service deadlines]
 R0[Assigned RR jobs if admitted]
 end
 subgraph C1[Core 1: baseline musical processing]
 P[Ordered Per Block chain in SRAM]
 R1[Assigned RR jobs if admitted]
 end
 C0 <--> A[Shared SRAM: ownership and publication]
 C1 <--> A
 A <--> X[Optional PSRAM / flash / storage staging]
```

The initial dual-core MCU profile places peripheral IRQs, USB host/device, TDM/I2S, storage and transfer services on Core 0 where hardware permits. Core 1 runs the admitted musical PB chain in SRAM plus reserved RR capacity if available. Use PIO/DMA and short IRQ handlers; qualify actual driver/IRQ routing, USB Audio, TDM and I2S service deadlines. SD completion time may vary. HAL is not entirely best-effort.

Each scheduled instance has one owner core. No shared work-stealing RR queue. Different jobs may run concurrently but the same mutable instance must not. Exchange published regions and requests with defined ownership and target-appropriate acquire/release or equivalent synchronization. Never wait on another core from PB. Cross-core dependencies use prepared lead or bounded handoffs, not an implicit barrier. Allocate SRAM banks, DMA channels/priorities and transfer bounds; measure residual interference. SRAM-only is not by itself a cycle guarantee. A compute node may run PB on both cores, an I/O-heavy node may reserve one for services, and a small profile may use one core. The planner allocates CPU time alongside memory and peripheral resources.

## Bounded callable operations and asynchronous completion

Every performance-time synchronous function returns within its declared bound, including Engine/library/HAL calls. It may compute a small result, copy a bounded range, publish a request, start DMA or report progress. It must not wait for a file, USB response, network peer, another job/core, unbounded lock or DMA completion. A full queue returns bounded BUSY/error; retry on a subsequent eligible turn. Slow operations use a descriptor, pending state, completion and publication.

```mermaid
sequenceDiagram
 participant P as PB or RR caller
 participant L as Callable library
 participant Q as Shared queue
 participant H as HAL or service job
 P->>L: Submit bounded request
 L->>Q: Publish descriptor
 L-->>P: ACCEPTED / BUSY / ERROR
 H->>Q: Consume request
 Note over H: DMA / storage / bounded service steps
 H->>Q: Publish result and ready range
 P->>Q: Poll on a later turn
```

Synchronous response time and asynchronous completion latency are separate guarantees. External media may have no finite guaranteed completion bound. A library invoked from PB must meet the stricter placement/timing contract transitively. Lua requires bounded interpreter slices, native bindings, memory and GC behavior; instruction hooks alone do not bound arbitrary C calls. Unqualified scripts run offline or outside the affected performance.

## SRAM-only Per Block baseline

On MCU targets, the complete PB hot path is in internal SRAM: instructions, literals, constants, stack, state, binding views, inputs/outputs, transitive helpers and any directly accessed sample/history data. Audit actual linked placement and reachable references, not just the entry's section. No flash XIP/PSRAM dereference, SD/file read or peripheral wait inside admitted PB. Large delay lines, samples and tape history require planned SRAM working windows or full preload for unpredictable access. An effect that cannot fit is not admitted unchanged.

Mapped PSRAM/flash remain directly usable by qualified non-PB work; they are not artificial filesystem objects. A bounded request schedules asynchronous staging into SRAM. RR and Callable still require justified synchronous bounds, including any external-memory stalls; otherwise stage/delegate. Flash erase/program and unsafe XIP changes remain stopped maintenance. External-memory PB exceptions are future qualification, not baseline permission.

PC/Linux/browser preserve logical regions and deterministic 32-frame contracts; OS/browser scheduling, page faults and runtime effects do not automatically provide a physical hard-real-time guarantee.

## Mutable routing once per block

For paths the Patchbay can change, default to RAM binding views resolved once per block, then use ordinary linear native loads/stores. The Patchbay library prepares an allowed binding/schedule revision; Engine publishes it coherently at an appropriate boundary. Readers have independent cursors or immutable views and sources remain valid for all. Compatible fanout needs no data copies; actual merge, split, conversion and mixing are optional Processing jobs. No compulsory musical router in the generic kernel. The planner prevalidates alternatives, job order, timing, note/release ownership, lifetimes and feedback delays.

Direct linking remains an optimization for immutable addresses. Direct-linked SRAM code can also use mutable RAM port tables; mutable binding does not imply XIP or per-sample indirection. Moving code/providers or changing truly fixed addresses requires a stopped prepared-image transition.

## Timing contract and offline admission

Every runtime entry declares its contract for the concrete build, target and workload. Suggested semantic fields, not frozen ABI:

| Field | Meaning |
| --- | --- |
| Entry and execution mode | PB, RR, Callable or startup/maintenance |
| Workload limits | PB frames = 32; voices, channels, events, iterations, output/request capacity, stack/heap/scratch |
| Inclusive bound | Maximum duration/cycles under stated assumptions; distinguish observed maximum, estimate and justified upper bound |
| Timing profile | CPU/ISA/ABI, clock, compiler/flags, linked image hash, memory regions, bus/IRQ/other-core assumptions |
| Dependencies | Actual callees/providers, conditional feature costs, memory and timing assumptions |
| Cadence/deadline | Required period, service interval, release/lead constraints |
| Evidence | Path/loop analysis, emulator counts, physical measurements, remaining assumptions and qualification |

Reusable packages are independent of final arena sizes. Timing evidence is bound to the selected image/profile; relink, clock, workload or interference changes may invalidate it.

The Workbench compiles and audits final target instructions and relocations, enforces finite loops/workload/call paths and bounded indirect-call sets, rejects unbounded recursion and blocking APIs, runs actual target binaries in a compatible emulator with offline instruction limits, counts instructions/memory accesses and exercises difficult paths. It derives conservative cycle bounds using target timing information and calibrated physical measurements. It checks per-core, service, memory, bus and ready-window constraints and emits the qualified schedule and report. No instruction counting or sandbox is needed in the real DSP inner loop.

Finite emulator and physical runs are not an absolute WCET proof. Instruction counts are not cycle counts. Multicycle instructions, branches, helpers, SRAM conflicts, DMA, IRQ bursts and clocks matter. Strict admission requires defensible path/workload bounds and a justified conservative timing model; unsupported/emulator-mismatched binaries stay unqualified. The same contract applies to trusted hand-authored code and generated C/C++/Faust/other frontends.

Evidence: [R35](sources.md#r-native-pool) counted FM2 1,942 native vs 8,185 VM instructions in the measured attack block (plus 279 host hooks per path). [R16](sources.md#r-r16) measured eight voices at 614 us for SRAM/SRAM vs 982 us for SRAM/flash under both competing DMA streams, in a different build/workload. [R159](sources.md#r-native-later) contributes functional comparisons, not deadline proof. [CPU emulators](sources.md#t-emulators) include rp2040js, Unicorn and unicorn.js; verify actual M0+/M33/Hazard3 instruction coverage rather than assuming a single JS port supports every target.

## Workbench and development

The browser Workbench manages Board and Memory Profiles, device/HAL mapping, module/library/asset catalog, editable graph, CPU/core allocation, PB/RR budgets, hardware/IRQ allowances, timing analysis, functional simulation, linking and deployment. Users choose resources; the planner verifies pins/PIO/DMA, memory, dependencies, timing, service cadence and compatible variants. It emits per-node prepared images and schedules with their validation evidence. Runtime loads and executes, reports counters/faults; it is not a full planner or linker.

Development remains PC-first: establish the ABI and fake HAL, independently test Engine components, a reference PB synth, callable binding library, RR prefetch and small Interaction surface. Combine them into a minimal vertical slice, cross-compile the same source, audit/emulate machine code and qualify real targets with maximum supported workload, both cores, competing DMA/USB/TDM/storage traffic and fault injection. No hardware run or certified WCET is claimed here.

Open implementation details: ABI/queue layouts, recovery thresholds, physical timing profiles, bounded service admission, analysis tools and final binary granularity. These are implementation gaps, not alternative architecture baselines.
