# miniMIDI v2 — Firmware Capability Inventory

**Inventory baseline: 27 December 2026.** This is the companion to the [consolidated firmware architecture](../architecture/README.md). It is a census and proposed interface boundary, not a prioritized development roadmap or a declaration of completed drivers.

Start here, then read the catalogue for the work you need:

| Document | Contents |
| --- | --- |
| [01 · Platforms and board profiles](01-platforms.md) | Browser, native PC, Linux headless, generic RP2040/RP2350, every miniMIDI board family, extra Android/ESP targets; hardware and deployment differences. |
| [02 · HAL capability catalogue](02-hal-catalogue.md) | Physical/virtual endpoints, configuration, interfaces, simulation, platform matrix and evidence references. |
| [03 · Portable module catalogue](03-module-catalogue.md) | Resident mechanisms, standard/native modules, musical functions, surfaces, storage services and computer tools. |
| [04 · Dependency and test map](04-dependencies.md) | Contract boundaries, PC-first conformance fixtures, cross-platform development handoffs. No development order is imposed. |
| [05 · Evidence and coverage register](05-evidence.md) | Pinned repositories, previous lab/board/module coverage and direct evidence links; gaps are explicit. |
| [06 · The five HAL device families](06-hal-device-families.md) | Communication Streams, Audio, Control, Pixels and Storage; shared-memory interfaces. |
| [07 · Binary module plan](07-binary-module-plan.md) | Five software families, 57 development units, complete 90-capability coverage, essential/optimal dependencies and representative PC-first slices. |

## Five HAL device families

The agreed Engine-facing classification is **Communication Streams, Audio I/O, Control I/O, Pixel Output and Storage I/O**. All exchange data asynchronously through designated shared-memory buffers. Communication Streams includes distinct MIDI messages and generic RX/TX byte protocols (UART, USB CDC, etc.). MIDI uses ordered messages without a mandatory per-event timestamp; pixel surfaces share a memory model, while APC feedback uses its MIDI path. See [06 · The five HAL device families](06-hal-device-families.md) for the controlling refinement. Platform and transport/deployment mechanisms are separate supporting infrastructure.

## Five software families

Processing (46 capabilities / 24 units), Interaction (12 / 11), Libraries (13 / 8), Engine (14 / 9), PC Tools (5 / 5). Control/configuration APIs are callable libraries except autonomous progress and Engine deployment. Execution modes are independent: Per Block, Round Robin, Callable and startup/maintenance. See [the full mapping](07-binary-module-plan.md) and [timing contracts](../architecture/08-module-execution-and-timing.md).

## Three boundaries, one performance

```mermaid
flowchart TB
  W[Browser / PC workbench: profiles, compile, allocate, link and deploy]
  P[Prepared per-processor performance plans]
  W --> P --> K[Resident kernel: startup, load, time, dispatch]
  subgraph Runtime[Selected native modules]
    M[Processing: mixer, instruments, effects, sequencer, tape]
    U[Interaction: APC, P85, panel, HID and optional Lua]
    S[Callable libraries: Patchbay, session, assets; RR services]
  end
  K --> Runtime
  M <--> A[Shared SRAM / optional PSRAM / read-only flash arenas]
  U <--> A
  S <--> A
  A <--> H[HAL: physical or virtual endpoint implementations]
  H <--> X[USB, audio, GPIO, storage, display, network, TDM, debug]
```

The same logical endpoints are available to portable modules whether their producer is a real USB controller, an operating-system API, an emulated device, a browser control or another processor. A platform advertises what is actually present and permitted. Unsupported hardware is not silently claimed as present; simulation is explicitly selectable and labelled. The headless player works without a browser, a network or a display.

**Examples:** USB host HID reports belong to HAL; gesture-to-pitch/CC/audio modulation belongs to a portable module. USB MIDI messages belong to HAL; APC page semantics and lights, and P85 split/pedal/command behavior belong to portable modules. I²S and codec registers belong to HAL; mixer and waveform processing do not. TDM transports local buffers and records between processors; SWD deploys a flashless worker. The computer owns full planning and linking.

## Reading the status correctly

- **P**: physical evidence for the stated earlier fixture; not a new-board qualification.
- **F**: functional host/browser/model/CPU-emulated evidence, with the specific boundary in the source.
- **B**: build/compile/link only; no physical functionality inferred.
- **D**: hardware design, historical implementation or interface brief; needs qualification on the new architecture.
- **N**: new requested capability or extension, not demonstrated here.

Several statuses may apply to different implementations of one capability. The platform matrix describes the **intended implementation route**, not a pass/fail release matrix. See [Evidence](05-evidence.md) and [the existing common release checklist](../../docs/one-minimidi.md). The newly agreed ABI, load plans and resource binding profiles are not implemented simply because an older lab performs the equivalent musical operation.

## Scope of the census

The census covers all checked-in firmware module directories and the computer tools, every hardware board family and all top-level lab areas in the reviewed tree, with particular attention to their briefs, round index and representative result reports. It includes v1 driver history and GridPico precedents, plus explicitly requested HID expansion. It also distinguishes production capabilities, optional integrations and lab-only instruments. The source register identifies the inspection boundary; this is not a line-by-line audit or a fresh execution of thousands of repository files.

Stable IDs Hxx (HAL) and Mxx (portable/system capabilities) in these files are inventory references, not wire protocol IDs or mandates to create that many binaries. Several capabilities can share one compiled package or library; one capability can have multiple implementations. Configuration fields and interfaces are semantic sketches to be formalized against the shared architecture. No fixed arena size, resource counts or CPU placement beyond hardware capabilities is introduced.
