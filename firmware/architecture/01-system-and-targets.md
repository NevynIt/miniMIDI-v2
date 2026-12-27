# 01 · System, targets and independent workstreams

[Architecture overview](README.md) · [Next: memory and time](02-memory-buffers-and-clock.md) · [Sources](sources.md)

## One software architecture, several executable targets

The common system consists of a resident kernel, platform HAL, shared-memory contracts and a collection of native modules. A base board and a compute-only processor use the same concepts and much of the same source, but need not contain the same components or binary. An ARM package cannot run as RISC-V code or as WebAssembly merely because the memory contract is the same.

| Target | Intended role | Important boundary |
|---|---|---|
| RP2040 / Cortex-M0+ | Small base, MIDI, light DSP, I/O or compute roles | 264 KiB internal SRAM; do not assume an FPU or RP2350-style memory-mapped writable PSRAM. |
| RP2350 / Cortex-M33 | Base and compute roles, native audio processing | 520 KiB SRAM; optional QMI-attached flash and PSRAM; compile for an agreed ARM floating-point/security ABI. |
| RP2350 / Hazard3 RISC-V | Additional native backend | Separate compiler target, relocation rules and calling convention; not the same package as M33. |
| Browser / WebAssembly | Editing, rehearsal, tests and simulated HAL | A WASM module and function table, not executable ARM bytes in linear memory. |
| Native Linux, including Raspberry Pi Zero-class systems | Reference player, host tools and hardware adapters | Build for the actual CPU and operating-system ABI; distinguish original Pi Zero from other Pi models. |

Physical capacities and memory-interface capabilities come from Raspberry Pi's [RP2040](sources.md#h-rp2040) and [RP2350](sources.md#h-rp2350) documentation. The target support matrix above is an architectural scope, not a declaration that all new module backends are implemented.

“RP2040-PiZero” in the old storage labs is a Waveshare RP2040 board. It is **not** a Linux Raspberry Pi Zero. Do not mix their memory, processor or storage measurements. [R138](sources.md#r-storage) identifies its test board explicitly.

## The four workstreams

```mermaid
flowchart LR
  S[Shared Architecture: contracts, memory, time, ABI and protocols]
  E[Portable Engine: musical behavior and standard modules]
  N[Native Modules: package toolchain and custom extensions]
  H[Platform HAL: peripherals and physical transport]
  W[Browser Workbench: integration, planning and deployment]
  S --> E
  S --> N
  S --> H
  E --> W
  N --> W
  H --> W
```

The shared architecture is a specification and small common implementation surface, not a message dispatcher inserted into every sample read. Its task is to make independently developed components agree on representation and lifetime. Once the planner has bound those components, the hot path can use normal native loads, stores and calls.

### Portable Engine

The portable runtime is composed of Processing, Interaction and Libraries plus independently developed Engine components. Patchbay and sequencer editing are callable libraries, sequencer/looper playback and instruments/FX are Processing, and optional Lua console is Interaction. Autonomous streaming/prefetch and network services are Processing with a less frequent service cadence. Basic oscillators and simple effects belong to the standard module library and should be easy to include in a default profile. “Available by default” does not mean “all permanently resident in every coprocessor kernel”.

Portable C++ source must not depend on GPIO numbers, USB-controller registers, board-specific filesystem objects or a particular QMI setup. It sees prepared memory views, timestamps and service contracts. A native module may implement a synth, MIDI transformer, recorder, alternative sequencer, parameter processor or orchestration feature; audio ports are optional.

Scheduling has two levels. The modular runtime dispatches the prepared Per Block chain every 32 frames, then one bounded Round Robin step per assigned core when it fits, and advances local audio time. Musical scheduling belongs to Processing and its callable editing/transport providers. A small kernel need not understand a score. All performance-time entries have declared inclusive execution bounds; see [execution and timing](08-module-execution-and-timing.md).

### Platform HAL

The HAL initializes clocks, GPIO, USB, SD interfaces, codecs/I2S, TDM, DMA and optional external memory. It implements transport and storage mechanisms. TDM's physical implementation and its simulator both belong here; its packet meaning, audio timestamps and buffer contracts are shared architecture.

The engine/HAL data path is shared buffers. The control path is asynchronous requests and completions, optionally exposed through short ABI wrappers. A wrapper that publishes a request must not turn a file read into a blocking audio-thread operation.

The same division permits a browser HAL to synthesize device events and storage stalls while the engine runs unchanged. Functional simulation does not establish physical timing margins.

### Native Module system

Standard engine modules and custom modules share packaging, dependency declarations, lifecycle and resource binding. There is no separate “privileged audio plugin” technology: all native code is trusted firmware code. The module toolchain can generate optimized target-specific kernels while preserving portable interfaces.

The package may require a wavetable, several audio windows, an event stream, a service capability or another module. It declares sizes and constraints; the computer decides concrete addresses. An incompatible or too-small target cannot load the configuration, but changing from a 16 KiB to a 128 KiB module pool does not require recompiling the reusable package.

### Shared Architecture

This workstream owns arena semantics, module ABI, function-table contracts, time and event representation, asynchronous service descriptors, performance-plan format and interprocessor data meanings. Exact serialized encodings are versioned separately from this high-level architecture. [Chapter 03](03-native-modules-and-linking.md) describes the ABI boundary; [chapter 04](04-storage-and-streaming.md) describes services.

## Resident kernel and startup

The small resident nucleus should provide only the mechanisms needed to bootstrap a prepared system: startup, minimal diagnostics, loading explicit memory ranges, zeroing state, entering configured modules, clock/dispatch machinery and access to required HAL services. A base profile includes its configuration transport; a flashless worker need not carry a complete USB stack, UI, filesystem, Lua runtime or dependency solver.

The early UI remains distinct from the main modular UI, following the original project direction. Where present, buttons, RGB and OLED should provide startup status and performance selection before complex services are started. It is a small fail-safe startup interface, not a second GUI that silently retakes control later. After handoff it stops using its large working state; a tiny resident status/recovery surface may remain where needed. No fixed footprint is claimed.

```mermaid
flowchart LR
  ROM[Chip ROM / SWD entry] --> BOOT[Minimal startup and required HAL]
  BOOT --> UI[Early UI or headless configuration interface]
  UI --> PLAN[Select a stored performance plan]
  PLAN --> LOAD[Load sections and bind contexts]
  LOAD --> INIT[Initialize local state, then connect services]
  INIT --> RUN[Start configured jobs at an agreed frame]
```

The “one UF2 per architecture” distribution goal applies within a documented compatibility envelope. The bootstrap must already work with the board's boot flash, clocks and USB electrical setup before a stored GPIO profile can be read. Runtime GPIO configuration cannot repair an incompatible boot flash protocol or make an unsupported pin multiplexer connection possible. Unsupported boards may need another bootstrap variant. [UF2](sources.md#h-uf2) is a transfer format, not a hardware-compatibility guarantee.

## Core profiles and admission

The initial dual-core MCU profile assigns hardware IRQs/services, USB, TDM/I2S, storage and DMA coordination to Core 0, and the musical Per Block chain in SRAM to Core 1. Each may have an independent, explicitly assigned Round Robin list. Deadline-bearing HAL services retain their required cadence and allowances. The user can select single-core, split or dual-processing profiles; the Workbench admits them only against the qualified timing and memory assumptions. No shared work-stealing queue or preemptive module threading. A returning overrun first defers Round Robin; a missed block deadline remains a fault. See [timing contracts](08-module-execution-and-timing.md).

## Flashless compute extension

The agreed compute-board arrangement is **one flash-equipped RP2350 controller plus three flashless RP2350 workers**. The controller may also do musical processing. The main miniMIDI base communicates with the controller; the controller owns the SWD deployment links to its peers.

```mermaid
flowchart TB
  B[miniMIDI base board] <-->|stack control and TDM| M[Compute controller: RP2350 + flash]
  M -->|SWD| W1[Worker 1: RP2350 + SRAM]
  M -->|SWD| W2[Worker 2: RP2350 + SRAM]
  M -->|SWD| W3[Worker 3: RP2350 + SRAM]
  T[TDM: shared audio time and configured data channels]
  M <--> T
  W1 <--> T
  W2 <--> T
  W3 <--> T
```

PSRAM is optional per processor, not implied by this diagram. A worker can operate with only its internal SRAM. SWD supplies code/state initialization and control; TDM supplies runtime communication. SWD support for loading, halting and inspecting software is documented by [Raspberry Pi](sources.md#h-rp2350); exact multi-target wiring, transfer bandwidth and the miniMIDI controller implementation still require a test.

A reload can leave unrelated processors running, but the worker being overwritten is stopped, its affected outputs are retired or muted, and its buffers become valid again only after initialization and a fresh start epoch. “During system operation” must not be interpreted as unrestricted writes into code currently executing. The baseline performance transition may stop the whole affected chain; seamless migration is not required.

## Direct interfaces versus remote communication

A direct native function call is possible only inside one processor address space. A module on another chip is reached through explicit requests/events and replicated buffers over transport. The planner can create that connection automatically, but it cannot substitute a remote address into a local branch instruction.

This distinction is especially important for an LFO that modulates synths on several processors. The producer publishes a parameter bank or sample-rate modulation block tagged for a future frame. Receivers stage it locally and apply it at that frame. The producer's local synth must use the same effective time if parallel modulation is intended. A shared TDM clock prevents drift; it does not eliminate transmission and processing latency. See [distributed modulation](02-memory-buffers-and-clock.md#tdm-and-distributed-modulation).

## Performance activation is not module loading

All code and resources required by a saved performance are planned beforehand. A loaded module can be inactive until the Patchbay or musical controls enable it. Whether inactive state freezes, continues silently or is reset is a module contract—not something the loader guesses.

Changing parameters, note data, patterns, gains or selection among prepared routes is normal runtime work. Changing a module's direct buffer address, moving executable code, changing a required table's size or replacing a dependency requires a new prepared plan or an explicit stopped reconfiguration. Mutable route bindings default to RAM views resolved once per block, with coherent publication and prepared execution order; optional routing/merge/mix processors handle actual data transformations. No rewriting synth code for permitted live switches.

## Development handoffs

| Workstream | Deliverable to other teams |
|---|---|
| Shared Architecture | Versioned contracts, target descriptors, examples, compatibility rules and reference tests |
| Portable Engine | Portable source, explicit lifecycle, behavior fixtures and resource requirements |
| Native Modules | Target packages, symbol/relocation audit, section sizes, dependencies and machine-code fixtures |
| HAL | Board capabilities, drivers/adapters, service behavior and measured transport characteristics |
| Browser integration | Reproducible compiler bundle, static planner, image builder, simulator and deployment UI |

No team should hardcode an example arena capacity into its public module interface. No team should silently move slow I/O into a real-time callback. These two rules preserve the independence that motivated the architecture.
