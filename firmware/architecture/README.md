# miniMIDI v2 — Consolidated Firmware Architecture

**Configure and link on the computer. Load a prepared system. Perform with native code.**

Architecture baseline: **26 December 2026**. This document set records the design agreed with Jill. It specifies the intended architecture, not a claim that the existing Crossing firmware already implements it. Existing experiments are identified separately in [Evidence and validation](07-evidence-and-validation.md).

## Start here

miniMIDI is a configurable musical system assembled from native modules. A browser workbench knows the hardware, selects modules and assets, allocates memory, resolves dependencies and links each processor's performance image. A small resident kernel executes the resulting loading plan. During a performance, code placement and direct resource bindings remain fixed; musical state, parameters, sequences and activation of already prepared paths remain live.

The central contract is **shared memory plus a common audio timeline**. Locally, modules and hardware adapters exchange audio, MIDI, modulation, commands and state through shared regions. Between processors, TDM transports selected regions and timed records. It is the physical extension of the internal software bus, **not cache-coherent shared RAM and not a remote function-call bus**.

Three data arenas provide different memory characteristics: internal SRAM, optional PSRAM and normally read-only flash assets. A separate native-code pool uses 2 KiB allocation units and allows multislot modules. All capacities are firmware/profile choices, not global constants. A reusable native package targets an architecture and ABI; **it does not target one device's memory profile**. The final linked performance image does.

## The complete picture

```mermaid
flowchart TB
  subgraph Computer[Browser or computer workbench]
    HW[Board profiles and stack topology]
    SRC[C++ / Faust / DSP assembly / other frontends]
    LIB[Native package and asset library]
    BUILD[Compile, resolve dependencies, allocate, link and simulate]
    IMAGE[Deployment bundle and per-processor performance plans]
    HW --> BUILD
    SRC --> LIB --> BUILD --> IMAGE
  end
  IMAGE -->|USB serial / file transfer| BASE
  subgraph System[miniMIDI system]
    BASE[Base board: bootstrap, early UI and performance selection]
    CAT[Flash / SD catalog: modules, assets and saved plans]
    BASE <--> CAT
    BASE -->|select and load prepared plan| K
    subgraph Processor[Each processor]
      K[Small resident kernel: loader, clock and dispatch]
      HAL[Platform HAL: USB, SD, I2S, TDM, DMA, GPIO]
      E[Portable engine modules: Patchbay, Sequencer, Looper, Lua, basic synths and FX]
      N[Custom native modules: audio, MIDI, automation and services]
      API[Versioned engine function table and module contexts]
      S[SRAM shared arena]
      P[Optional PSRAM extended arena]
      F[Flash asset arena and context-linked XIP code]
      K --> E
      K --> N
      E <--> API
      N <--> API
      E <--> S
      N <--> S
      HAL <--> S
      E <--> P
      N <--> P
      F --> E
      F --> N
    end
    BASE -->|stack configuration| HAL
    HAL <-->|TDM: audio, MIDI, modulation and data| PEERS[Other processors and boards]
    M[Compute-board controller with flash] -->|SWD load / halt / start| C[Three flashless RP2350 coprocessors]
    M <-->|TDM runtime traffic| C
  end
```

This is a logical diagram. A given processor need not include every module, interface or memory. Flash and PSRAM may hold code and data in distinct reservations; the boxes do not imply extra physical chips.

## Choose your reading depth

| Reader's question | Read next |
|---|---|
| What runs where, and what are the targets? | [01 · System, targets and workstreams](01-system-and-targets.md) |
| What does an arena contain? How do moving buffers work? | [02 · Memory, buffers and clock](02-memory-buffers-and-clock.md) |
| How do native modules, ELF, relocation and the ABI work? | [03 · Native modules and linking](03-native-modules-and-linking.md) |
| How can storage be asynchronous without blocking audio? | [04 · Storage, streaming and transfers](04-storage-and-streaming.md) |
| How does a browser turn modules into a working stack? | [05 · Build, bootstrap and deployment](05-build-and-deployment.md) |
| Which languages, compilers and existing loaders can we reuse? | [06 · Toolchains and research](06-toolchains-and-reuse.md) |
| What is proven, measured, proposed or still missing? | [07 · Evidence, budgets and validation](07-evidence-and-validation.md) |
| Where are the original papers, code and lab decisions? | [Source register](sources.md) |
| Can I explore the design visually? | [Interactive architecture explorer](explorer.html) |
| What is a performance plan supposed to describe? | [Illustrative manifest](examples/module-manifest.json) and [performance plan](examples/performance-plan.json) |

**Suggested first pass:** this overview → the diagrams in chapters 02, 03 and 05 → the explorer. The remaining material is reference depth, not a prerequisite for understanding the model.

The HTML explorer is self-contained and offline-capable: download it and open it in a browser. GitHub's repository viewer displays HTML source rather than running it. It may also be served by an existing HTTPS/static site; this documentation does not enable or modify GitHub Pages. It performs no device access, compilation, firmware update or audio playback.

## Capability inventory

Continue with the [HAL and native module inventory](../inventory/README.md) for the full endpoint/platform matrix, functional module catalogue, dependency fixtures and evidence crosswalk. It deliberately separates the architecture from the later prioritized development plan.

The [five HAL device families](../inventory/06-hal-device-families.md) refine the Engine-visible protocol boundary: MIDI I/O, Audio I/O, Control I/O, Pixel Output and Storage I/O. Each uses asynchronous shared-memory exchange. The baseline MIDI record has no mandatory individual timestamp; timing is implicit in its exchange window. This later refinement controls over earlier interface sketches, without removing musical scheduling or diagnostic time information.

## Architectural decisions

| Decision | Consolidated position |
|---|---|
| Complexity placement | Planning, dependency resolution, resource placement and full linking belong on the computer. |
| Device responsibility | Load explicit destinations, initialize, bind contexts, establish time and execute a prepared schedule. |
| Musical engine | Portable C++ components; standard engine features and user extensions use the same native-module mechanism. |
| Resident kernel | Small generic nucleus plus the HAL needed for startup; no universal full musical engine required on every processor. |
| Module identity | Architecture + ABI + required capabilities + binding model; independent of arena sizes and placement. |
| Direct-linked modules | Specialize code and resource addresses before performance; prefer SRAM for timing-critical paths. |
| Context-linked modules | Immutable code with a RAM context; preferred model for reusable flash XIP modules. |
| Allocation | 64-byte data blocks; 2 KiB native allocation units, with contiguous multislot allocations. Pool capacities are configurable. |
| Shared buffers | Static regions and circular tracks with history/current/future; not merely double buffers. |
| Clock | Per-processor frame clock, aligned to TDM where present; block-level coordination, no mandatory global barrier. |
| Storage | Asynchronous requests and completions, with readiness separate from scheduled use. |
| Coprocessor boot | A flash-equipped compute-board controller loads its three flashless peers through SWD. |
| Performance lifetime | Stable code placement and bindings. Reconfiguration is an explicit stop/load/init/start transition. |
| Trust and overhead | Trusted native code; no sandbox, instruction metering or mandatory per-sample access checks. |
| Numerical parity | Best effort; preserve identical fixed-point fixtures where practical, without sacrificing every target optimization. |
| Source languages | C/C++, Faust and existing DSP assembly are frontends, not competing runtime architectures. |

A small ABI metadata check at load time, a queue completion flag, or required DMA publication ordering is not a runtime sandbox. The design removes speculative protection from the audio inner loop, not the synchronization necessary to move real data.

## Vocabulary that prevents ambiguity

**Native package** is reusable compiled material with sections, imports, exports and requirements. **Performance image** is the result of linking packages for one processor's concrete memory plan. **Deployment bundle** installs flash content, board settings and a set of saved plans. **Performance plan** tells the runtime exactly what to load and start. A plan may reference installed content rather than duplicate it.

**Engine module** describes functionality. **Direct-linked** and **context-linked** describe binary binding. **SRAM**, **PSRAM** and **flash** describe placement. These are separate axes: a standard sequencer is still an engine module whether resident in SRAM or implemented as a context-linked XIP component.

**Block** means 32 audio frames in the baseline PCM16/48 kHz profile. **TDM slot** means a word position on the wire. **Native slot** means a 2 KiB code-allocation unit. They are unrelated units despite the common word “slot”.

## Status and scope

The agreed direction is consolidated. The binary manifest encoding, opcode values for loading plans, exact function-table layout, universal-bootstrap compatibility list and browser compiler distribution are **not frozen specifications**. Examples in this directory make the contracts concrete; they are not drop-in firmware interfaces.

Existing lab measurements remain valuable but do not validate the whole new architecture. In particular, CPU emulation is not a timing test; RAM-only kernels are not a complete live audio product; and the supplied Crossing 1.5 size report is not a measurement of a future modular kernel. See [the evidence boundary](07-evidence-and-validation.md#evidence-levels).

The source snapshot reviewed for this document set is [miniMIDI-v2 f27b454c4caa476c75c3afefbd4c97003e65ae07](https://github.com/NevynIt/miniMIDI-v2/tree/f27b454c4caa476c75c3afefbd4c97003e65ae07). Historical design documents are retained, not rewritten to imply that their implementations already satisfy this architecture.
