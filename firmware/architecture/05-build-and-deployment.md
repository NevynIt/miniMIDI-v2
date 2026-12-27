# 05 · Browser build, bootstrap, flash deployment and performance loading

[Overview](README.md) · [Previous: services](04-storage-and-streaming.md) · [Next: toolchains](06-toolchains-and-reuse.md) · [Deployment explorer](explorer.html#deployment)

## Keep the expensive decisions off the microcontroller

The browser/computer is the system builder. The device is a small loader and performer. Given a known stack, the workbench can decide which modules run on which processor, where their code and data live, how buffers connect and how much transport lead is needed. It can emit a complete loading plan rather than asking a Lua script on a small MCU to solve those choices at startup.

Lua remains useful as an authoring/configuration language on the computer and as an optional performance module when explicitly selected. It is not a prerequisite for loading every performance. A stored plan is a deterministic sequence of data/loading operations, not a general-purpose script interpreter hidden in the kernel.

```mermaid
flowchart TB
  B[Board descriptions: CPU, memory, pins and peripherals]
  T[Stack topology: base, extensions and SWD workers]
  M[Required modules, assets and musical configuration]
  B --> R[Resolve capabilities and dependency closure]
  T --> R
  M --> R
  R --> A[Allocate code, state, arenas and transport channels]
  A --> L[Link SRAM paths and prepare context / XIP bindings]
  L --> C[Emit manifests, section copies, init order and schedule]
  C --> S[Emulate target paths, validate memory and timing budgets]
  S --> D[Deployment bundle + saved performance plans]
  D --> F[Install catalog / assets / XIP code when required]
  D --> P[Load prepared performance without reflashing]
```

## Separate the artifacts

| Artifact | Scope | Changes when |
|---|---|---|
| Bootstrap UF2 | Supported CPU/board boot envelope | Bootstrap, required HAL or compatibility changes |
| Board Profile | GPIO assignments, interfaces, memory devices and topology role | Wiring or hardware configuration changes |
| Memory Profile | Reserved regions and available capacities | Firmware allocation policy changes |
| Native Module Package | Architecture, ABI, binding model and declared resources | Module implementation or ABI changes |
| Installed Library/Catalog | Module and asset identities with flash/SD locations | Content is installed, removed or moved |
| Deployment Plan | Flash layout and installation operations | Installed layout changes |
| Performance Plan/Image | Concrete per-node links, regions, contexts and schedules | Musical system or its placement changes |

Changing a memory profile does not invalidate the original architecture-compatible module package. It generally invalidates a previously linked performance image that contains absolute addresses. A catalog move can similarly require regenerating plans that embed those asset addresses. Track this explicitly rather than discovering it during a performance.

## Bootstrap and commissioning

The distribution goal is a small RP2040 bootstrap UF2 and a small RP2350 ARM bootstrap UF2 for their supported hardware envelopes. RISC-V and host/WASM targets are separate build variants. The initial flash region is deliberately bounded so devices with a smaller compatible flash can use the same bootstrap. The exact reservation is not chosen by this document.

On an unconfigured base, the bootstrap exposes a minimal serial/configuration interface. It can return the workbench URL and device capabilities. An optional small virtual USB drive can contain the link and status information; the whole browser application does not need to live on the board.

The workbench can be hosted on a static HTTPS site such as GitHub Pages or distributed as an offline application. Web Serial depends on browser support, a permitted secure context and explicit user permission; a downloaded file working as an offline viewer does **not** prove that every browser permits hardware access from `file://`. Provide a native serial/CLI route where needed. [Web Serial](sources.md#h-webserial).

The Board Profile specifies valid TDM lanes, SD interface, codec and other GPIO usage. The planner checks conflicts, multiplexing and reserved pins. A generic HAL may interpret supported pin mappings at runtime; a generated HAL variant is also possible when a peripheral combination requires code not in the bootstrap. Arbitrary wiring does not become valid simply because it is described in JSON.

There is a bootstrap dependency boundary: the resident transport must be able to receive the first profile and necessary driver code. If SD access is initially unavailable, serial can first supply a RAM-resident driver or supported interface configuration. A driver cannot depend on being loaded from a medium that only that same missing driver can read.

## Flash installation is not performance loading

```mermaid
stateDiagram-v2
  [*] --> Bootstrap
  Bootstrap --> Commissioning: connect workbench
  Commissioning --> Installation: board profile and flash deployment
  Installation --> Ready: catalog published
  Ready --> Loading: select saved performance
  Loading --> Initialized: ranges ready and contexts bound
  Initialized --> Performing: start at agreed epoch/frame
  Performing --> Ready: stop and retire affected work
  Ready --> Installation: explicit content update
```

A flash deployment can install XIP modules, immutable samples/tables, catalog records, board settings and alternative performance plans. Keep the bootstrap region separate from ordinary content updates. “64-byte arena block” and “2 KiB module allocation unit” are logical units; erase/program operations use the memory device's real geometry.

Flash programming must respect XIP access restrictions for the executing core, other core, interrupt/vector paths and DMA. The same external interface may also be serving PSRAM. Installation therefore normally happens in a stopped maintenance state with required code/data in a safe location. The SDK's [flash APIs](sources.md#h-flash) are mechanisms to study, not a promise that an arbitrary active configuration is safe to update.

Catalog integrity and a defined publication point prevent a partial installation from being mistaken for a complete one. Exact crash-recovery/atomicity mechanics are implementation work; no mandatory full duplicate flash image or security-signature infrastructure is imposed by this architecture. The resident bootstrap must remain reachable by the supported recovery route.

## Catalog and installed XIP modules

A catalog entry identifies content, version/ABI, byte length, storage range, format and integrity metadata. Flash code and assets can be read directly through XIP where supported. Installed XIP modules use **RAM binding contexts** for performance-specific resources. Their internal placement is handled by PIC or by deployment-time linking at a known flash address.

A direct-linked RAM image can still be stored in flash as ordinary file/blob data. Loading it means copying it to its planned execution address; storing a RAM-targeted image in flash does not make it executable correctly in place.

A sample bank, table or module need not be duplicated for every saved plan. Several plans can refer to one installed version. If a plan assumes the bank's exact address or content, the catalog generation/identity check must catch a mismatch before activation.

## The offline linker pipeline

1. **Select target variants.** Match ISA, float calling convention, ABI revision, binding model and required services.
2. **Resolve dependencies.** Include required providers, reject missing/conflicting versions and group cyclic link dependencies.
3. **Allocate.** Place code, constants, contexts, per-instance state, stacks and shared regions; reserve HAL/DMA resources.
4. **Bind.** Resolve imports/exports, arena symbols and resource references. Determine direct branches or permitted veneers/table calls.
5. **Produce images.** Apply relocations for the fixed plan; leave only explicitly supported simple load operations/context initialization on the device.
6. **Schedule and connect.** Allocate Per Block/RR/mandatory service budgets per core; bind mutable route views, check ordered dependencies, event destinations, TDM lead, storage priming and start epochs. Validate target-specific inclusive timing bounds against the full selected profile before strict admission.
7. **Record evidence.** Save versions, build options, memory map, symbol map, source identities and tests alongside the plan.

Link cycles do not require modules to be copied in dependency order: addresses are assigned first. Initialization order and signal-feedback timing are different questions. [Chapter 03](03-native-modules-and-linking.md#dependencies-and-cycles) covers these distinctions.

Browser-hosted compilation is a goal with concrete precedents, not a claim that a prebuilt Faust browser package automatically emits RP2350 ELF. A browser compiler bundle still needs the target backends, headers, runtime helper libraries, linker and packer. A native computer build can produce identical artifacts while that packaging is being completed.

## Workbench timing admission

The browser Workbench includes a timing profile editor/database, per-core capacity planner, workload-bound and placement checks, target-code inspection and emulator-based instruction/path tests, and an admission report. User-selected core budgets are independent of functional families. Match the exact CPU, clocks, compiler, linked image, RAM bank/placement, event/voice limits, IRQ/service allowances and DMA/other-core interference assumptions. Reject unsupported/unbounded strict configurations; measured maxima and instruction counts alone are not proof. Emit explicit per-core schedules and qualified limits alongside existing memory and deployment plans. The same toolchain can run natively on PC while browser packaging matures. [Timing contracts and overrun policy](08-module-execution-and-timing.md).

## What the MCU actually executes at load time

A prepared plan can be implemented with operations such as `COPY_RANGE`, `ZERO_RANGE`, `SET_CONTEXT`, `INITIALIZE`, `CONNECT`, `CONFIGURE_TRANSPORT` and `START_AT_FRAME`. Names here are descriptive, not allocated opcodes.

Each operation has explicit targets. The runtime checks that the plan matches the board/kernel ABI and fits declared regions, performs the transfers, waits for asynchronous readiness outside audio processing, then activates the prepared graph. It does not choose which synthesizer implementation to use, resize a delay, resolve arbitrary symbols, search for space or compile Lua.

The device may still initialize hardware, open files and observe readiness/error states. Moving planning offline does not mean assuming that an SD card is always inserted or every peripheral responds instantly.

## Multi-processor deployment through SWD

The compute controller receives the prebuilt sections for its three flashless workers. It halts/resets the affected worker, initializes required state, writes SRAM through SWD, sets up the execution entry and releases the worker. A worker can first run a small stage that initializes optional PSRAM before receiving content destined there. Exact ARM register/core-start sequencing belongs to the validated HAL/deployment implementation.

```mermaid
sequenceDiagram
  participant UI as User / stored plan selector
  participant Base as Base performance manager
  participant Master as Compute controller with flash
  participant Worker as Flashless worker via SWD
  UI->>Base: Load performance P
  Base->>Master: Prepared image and operation list
  Master->>Worker: Halt affected execution and populate RAM
  Master->>Worker: Start resident runtime / configured image
  Worker-->>Master: Local readiness
  Master-->>Base: Worker ready for epoch E
  Base->>Master: Start at audio frame K
  Note over Master,Worker: Runtime buffers and events travel over TDM
```

A single high-level performance-selection command can orchestrate the chain, but it is not one physically atomic write across every board. Until all required nodes are ready, keep the affected path stopped or apply an explicit partial-availability policy. Unrelated paths may continue if the plan says they are independent.

The controller's SWD engine is not an implicit runtime remote-memory API. Runtime traffic uses the shared transport contract. Loading while another board performs is possible in principle; its effects on timing and bus/power resources must be measured.

## Selecting performances without a browser

Once deployment has installed the content and plans, a user can select a performance from the startup UI, PC app, serial interface or stored boot preference. A plan may live on SD or flash and refer to sources on either. The controller can load the entire stack without invoking a compiler or dependency planner.

During performance, parameters and patterns remain editable, and prepared routes/modules can be enabled or disabled. Permitted mutable binding/schedule revisions are published at block boundaries; the planner prevalidates alternatives and timing. No general live linker is required. Loading a new configuration is an explicit lifecycle transition. No requirement for seamless held-note preservation, on-the-fly compaction, arbitrary live relinking or automatic voice migration is included in the baseline.

## Debugging and reproducibility

Keep full ELF/debug symbols and a final address map on the computer even when the device sees only compact ranges. Record which module image occupied each execution address and which resource symbol was bound to each region. That makes SWD fault addresses meaningful without expanding every target package with source strings.

A build record should include source/module hashes, compiler/linker/packer versions, flags, target ABI, Board/Memory Profile identity, catalog generation, final image hash, section sizes and test fixture results. The original source package remains reusable even when this particular performance image is retired.
