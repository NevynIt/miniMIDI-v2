# 07 · Evidence, memory budgets and validation plan

[Overview](README.md) · [Previous: toolchains](06-toolchains-and-reuse.md) · [Source register](sources.md) · [Crossing report](evidence/crossing-1.5-footprint.md)

## Evidence levels

This architecture incorporates design decisions, existing experiments and external implementation references. They have different evidential weight:

| Label | What it establishes | What it does not establish |
|---|---|---|
| Architectural decision | The intended miniMIDI contract agreed in this design | An existing implementation or measured footprint |
| Physical experiment | Behavior of one stated board/build/workload | A universal worst-case bound or another configuration's performance |
| CPU emulation | Results of executing the tested target instructions and memory map | Real peripheral, cache, DMA or wall-clock behavior |
| Host/WASM comparison | Functional behavior and source portability for the tested fixtures | MCU timing or correctness of an unexecuted target binary |
| Linked-size report | Sections/symbols present in a particular build | Independent removal savings or future module residency |
| Analytical model | Consequences of explicit assumptions | A physical measurement |

The baseline source snapshot for the internal links is [f27b454c4caa476c75c3afefbd4c97003e65ae07](https://github.com/NevynIt/miniMIDI-v2/tree/f27b454c4caa476c75c3afefbd4c97003e65ae07). Later builds should record their own source pins rather than treating this document as a moving benchmark database.

## What the repository already contributes

| Study | Relevant evidence | Limitation |
|---|---|---|
| v1 DSP/USB buffers | Time-relative ring indexing and separate read/write cursors | Different historical block configuration; not a complete established TDM implementation |
| Audio-buffer ADRs | Moving history/current/future windows, shared writes, timeline semantics | Some documents define proposals or older profiles, not one universal final implementation |
| R16 | Physical comparison of VM, resolved chain and native execution; flash-contention timing | One fixed-point FM workload and deliberately conservative flash setup |
| R17 | SRAM-loaded native code and swaps on physical RP2350; PIC/relocation tests | Restricted module shape and simulated media staging |
| R35 / R36 | Shared code/table dependencies, relocation, pool moves; later physical timing | Historical 1 KiB pages; moves park playback; not generic C++ support |
| R132 | 128 native FM programs, shared objects and ARM execution in emulation | Browser fixture uses C++ equivalents; no physical deadline result for this pack |
| R159 | Native/VM and host/WASM/M0/M33 functional comparisons for a compact rack | Constrained engine subset, not the new general module system |
| R138 | Real storage latency traces and prefetch experiments | One RP2040/card setup; not Linux Pi Zero or a universal SD bound |
| R160 | Score/tape lifecycle, buffer service and replay experiments | Test-image size includes more than a standalone sequencer |

Source entry points: [original buffers](sources.md#r-original), [R16](sources.md#r-r16), [native loading/pool](sources.md#r-native-pool), [R132/R159](sources.md#r-native-later), [storage](sources.md#r-storage), [sequencer](sources.md#r-sequencer).

## The flash-contention result matters, but it is not PSRAM latency

R16 tested eight FM voices on one 150 MHz RP2350 ARM core, with 32-frame jobs at 48 kHz. The following are maximum complete-job times with concurrent SRAM and flash DMA traffic:

| Interpreter location | Active 12-byte VM program | Maximum job time |
|---|---|---:|
| SRAM | SRAM | 614 µs |
| SRAM | Flash | 982 µs |
| Flash | SRAM | 2,459 µs |
| Flash | Flash | 2,485 µs |

The nominal block interval was 666.667 µs. The experiment demonstrates that even a small hot external-memory dependency can change deadline behavior under contention. It does **not** say that reading twelve bytes always takes hundreds of microseconds, or that those numbers are individual flash-access latency.

The flash was using conservative `03h` serial reads with QMI divider 12, not an optimized quad-flash configuration. The workload and competing DMA pattern were deliberate stress conditions. The [R16 report and raw placement/timing references](sources.md#r-r16) define the measurement boundary.

R16's `results/psram.csv` is a model using assumed copy rates of 10, 20 and 40 MB/s. It is not a physical PSRAM measurement. External [RP2350 PSRAM benchmark source](sources.md#h-psram-benchmark) is a useful reproduction candidate, but no external throughput number is adopted here as a latency guarantee.

The architecture retains directly addressable PSRAM for qualified slower entries and explicit staging; the baseline MCU Per Block path is internal SRAM-only, including accessed state, stack, tables and helpers. External-memory Per Block use requires later qualification. R16 is evidence for that decision, not a universal WCET bound.

## Native-code evidence and its limits

R17's reported swap workload reached 30 voices with a 561 µs peak whole job; the study also tested higher counts and reported 36 as the highest swap count within every individual block budget in that fixture. Staging took up to 122 µs in the running job, **including a simulated page source, not a physical SD transaction**. This supports separating preparation from the final activation change. It does not establish the size of the new resident kernel. [R17](sources.md#r-native-r17).

R35 reported small standalone FM bodies—176 B for its two-operator kernel, and 468/504/664 B for the tested six-operator algorithms—alongside shared tables and envelope code. Its packed first six components used 2,908 B. Those are tightly scoped kernels, not complete polyphonic instruments with every control and state allocation. [R35/R36](sources.md#r-native-pool).

R132 illustrates why shared code and tables should be charged once. Its program library uses common resources rather than duplicating an entire engine for each sound. R159 demonstrates useful fixed-point digital parity fixtures. Neither is evidence that all future Faust programs or C++ engine modules fit one 2 KiB unit. [Later native studies](sources.md#r-native-later).

## Timing qualification

The current [execution and timing contract](08-module-execution-and-timing.md) requires bounded synchronous entry durations for Per Block, RR and callable paths. The planner validates core allocations, timing profiles, mandatory service intervals and SRAM-only Per Block paths. R35's actual ARM emulator instruction hooks are useful code-path measurements (FM2 1,942 vs 8,185; FM1 5,014 vs 11,315 native vs VM, plus 279 host hooks in each measured path); these are instruction counts from a specific block, not cycle bounds. [R35 source](sources.md#r-native-pool). Static bounded-work analysis and calibrated target measurements are complementary. Test cold/hot paths, maximum legal events/voices, cross-core bank conflicts, DMA and IRQ bursts, and deliberate budget violations. Verify a returning PB overrun defers RR while all admitted PB jobs finish when possible; detect true misses and service starvation separately. No new timing measurements or certified bounds are asserted here.

## Crossing 1.5 footprint baseline

Jill supplied an agent's report for the Waveshare Crossing Live APC2 release, stating that its compiled bytes were matched against the released UF2. The report is preserved in [full here](evidence/crossing-1.5-footprint.md). This documentation has **not independently repeated that binary match or rebuilt the release**.

| Category | KiB | Share of used flash |
|---|---:|---:|
| Embedded content | 1,622 | 82.7% |
| All software, SDK, libraries and remaining data | 339 | 17.3% |
| Used | 1,961 | 100% |
| Available capacity | 2,048 | — |
| Free | 87 | — |

Reported approximate component attributions include Lua runtime/libraries 56 KiB, sequencer 26 KiB, Patchbay 7 KiB and audio tape 3 KiB. Individual voice kernels generally fall below 1 KiB, but synths share processing resources and cannot be assigned independent full-engine sizes from those symbols.

If all 1,622 KiB of embedded content were removed and no new costs added, the arithmetic leaves `2048 - 339 = 1709 KiB`, approximately 1.67 MiB. That is a theoretical flash headroom calculation—not a complete future storage design. Catalogs, fallback content, streaming machinery, module wrappers and altered link decisions change the final result.

It also does not imply that 339 KiB of software consumes only 339 KiB of all resources. SRAM state, BSS, stacks and heap are separate, and moving code from flash to SRAM changes residency. Modular builds may lose cross-component inlining or add veneers/context data. Conversely, selecting fewer features can reduce the loaded set. Measure rather than summing historical labels as independent modules.

## How each module should report memory

A useful module report separates:

| Quantity | Why it matters |
|---|---|
| `.text` | Executable instruction bytes |
| `.rodata` | Constants and shared/private tables |
| `.data` payload and RAM destination | Counts in stored image and writable residency |
| `.bss` | RAM reservation, not payload bytes |
| Per-instance state | Additional voices/streams can cost more without adding code |
| Shared-resource allocations | Count once for the owning performance/library |
| Stack demand | Include nested calls and interrupt/concurrency policy |
| Heap and scratch | Declare lifetime, bound and owner |
| Alignment and native-unit rounding | Real allocation can exceed section sums |
| Imports, helpers and veneers | Dependencies may be hidden in compiler output |

Build both a standalone module view and an integrated image view. Record compiler, flags, target ABI, link-time optimization policy and exact input revision. A difference between two full images is informative but not necessarily an exact ownership attribution when code is shared or inlined.

## What still needs to be frozen

| Contract | Responsible workstream | First useful acceptance check |
|---|---|---|
| Compact module/plan encoding | Shared Architecture + toolchain | Round-trip encode/decode and unknown-version rejection |
| Engine function table/root | Shared Architecture + Engine | Same module package bound against two compatible layouts |
| M0+ and M33 relocation subset | Native Modules | Audit actual emitted relocations and execute both images |
| XIP context-linked contract | Native Modules + HAL | One installed code image with two different RAM contexts |
| State/instance ownership | Engine + Shared Architecture | Shared code, distinct voice state, correct teardown |
| Async queue publication | Shared Architecture + HAL | Delayed completion cannot overwrite a retired destination |
| TDM epoch and effective time | HAL + Shared Architecture | One modulation source applied at matching frames on peers |
| SWD worker deployment | HAL | Repeated reset/load/start of three workers; unaffected path measured |
| Board bootstrap envelope | HAL | Documented flash/clock/USB variants boot before profile loading |
| Browser target toolchain | Workbench | Reproduce native-host build results from browser compiler inputs |
| PSRAM/cache policy | HAL + Native Modules | Measure random/sequential accesses and mixed CPU/DMA/XIP workload |

The chosen direction does not depend on first solving all possible optimization problems. A compact C++ module and one explicit image-loading path are enough to validate the essential separation.

## Incremental validation sequence

**1. Package correctness.** Produce small modules containing code, constants, initialized state, BSS and shared imports. Include a cyclic link graph. Place the same package at several addresses and bind different buffers. Verify the relocation result, Thumb handling, alignments and section ranges before executing.

**2. Lifecycle correctness.** Initialize local state, connect providers, start, stop and retire. A direct image must not be moved while active. A required service cannot disappear while consumers retain its address. No hidden constructor should run before its dependencies exist.

**3. Functional engine tests.** Exercise audio, MIDI-only and service-only modules. Compare event order and digital output using fixed-point exact fixtures or stated float tolerances. Test moving rings across wrap and future writes surviving until consumption.

**4. Async service tests.** Delay reads/writes, seek during preparation, exhaust prefetch, detach storage and change the configuration generation. Verify readiness, playhead mapping and explicitly selected failure behavior. Distinguish transfer completion from recording persistence.

**5. Physical placement tests.** Compare SRAM, flash XIP and PSRAM on the actual board with the actual flash/PSRAM protocol. Include both cores, DMA and competing I/O. Report distributions and observed maxima without describing finite trials as absolute worst-case proof.

**6. Stack tests.** Deploy the controller and three workers via SWD, establish a common audio epoch, route identical modulation data and measure effective timing. Reload the affected chain deliberately. Do not infer SWD loading bandwidth from CPU emulation.

**7. End-to-end authoring.** Configure hardware in the browser, produce a deployment, install it, disconnect the computer and select multiple saved performances from flash/SD. Reopen the build record and map a captured fault address back to its module.

## Documentation and visualizer checks

The included HTML demos are educational models: memory arithmetic, physical ring-slot rotation, address binding, prefetch depletion, timing admission/overrun deferral arithmetic and deployment stages. They are not emulators, performance benchmarks, hardware configuration utilities or a production linker.

Run `python3 tools/check_docs.py` from this directory to validate local links, anchors, JSON examples and allocation arithmetic. Optional browser interaction tests are documented beside the script. Tests do not connect to USB, use microphones, emit audio or modify firmware.

## What this baseline supersedes

The current contract moves system planning to the computer, uses directly addressable PSRAM for qualified non-Per-Block work with SRAM staging for baseline Per Block execution, uses multi-block circular tracks, keeps pool sizes configurable, and makes bit identity best effort. Functional families are separate from execution modes; control/configuration are mainly callable libraries. It replaces earlier immutable-route-only sketches with allowed block-boundary binding revisions and adds cooperative per-core timing admission. Historical labs remain intact as evidence, including their different block sizes and protection policies. They are not silently reclassified as implementations of these newer decisions.
