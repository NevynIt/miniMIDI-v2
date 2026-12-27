# 04 · Dependency and validation map (not a roadmap)

The [current 57-unit package plan](07-binary-module-plan.md) supplies primary ownership and essential/optimal development and runtime dependencies. This chapter retains the cross-capability contract and test map; its graph is not a mandatory link graph.

[Inventory](README.md) · [HAL](02-hal-catalogue.md) · [Native modules](03-module-catalogue.md) · [Evidence](05-evidence.md)

## Dependency groups

The purpose of this map is to expose the contracts that several independently developed components consume. An arrow expresses a dependency, not implementation priority, sequencing of agent assignments or an estimate of effort. Cyclic musical graphs are valid when their timing/state semantics are explicit; the offline linker may resolve cyclic symbol dependencies after all locations are assigned.

```mermaid
flowchart TB
  A[Shared architecture: data types, block clock, arenas, ABI]
  B[Board / memory / capability profiles]
  C[Prepared native modules and load plans]
  D[HAL endpoint identity, lifecycle and normalized records]
  E[MIDI and audio routing / shared values]
  F[Transport / sequencer / automation]
  G[Instruments / voices / DSP / mixer]
  H[Object / asset / stream services]
  I[Recorder / tape / project]
  J[APC / P85 / HID / panel / session]
  X[Native host & WASM conformance harness]
  A --> C
  B --> C
  A --> D
  B --> D
  A --> E
  D --> E
  E --> F
  E --> G
  H --> G
  A --> H
  D --> H
  F --> I
  G --> I
  H --> I
  E --> J
  F --> J
  I --> J
  D --> J
  A --> X
  C --> X
  D --> X
  E --> X
  F --> X
  G --> X
  H --> X
  I --> X
  J --> X
```

The graph is a contract dependency view, not a mandatory call path. The hot DSP path accesses already linked buffers, not this chain of services. A headless looper may omit all visual surfaces. An autonomous LFO or MSP may run with no connected public ports. A host library parser may be used offline to prepare assets that a small target consumes without that parser.

## Common contract deliverables

| Boundary | Interfaces / shared fixture inputs | Producers and consumers |
| --- | --- | --- |
| Target and profile | ISA/ABI, board capabilities, memory map/attributes, GPIO/PIO/DMA and transport resources, real/virtual identity | Workbench, HAL, loader |
| Shared memory | 64-byte units, named region handles, static/ring semantics, alignment, frame labels, visibility and lifetime | HAL, DSP, mixer, recorder, service worker |
| Time | absolute audio frame/epoch, stable block reference, implicit MIDI delivery window and order (no mandatory per-event timestamp), musical scheduling distinct from USB/OS timing | Scheduler, transport, USB/TDM, sequencer, DSP |
| Events and ports | endpoint/cable IDs, connection generation, direction, ordered MIDI and distinct generic byte streams, normalized control axes/buttons/contacts, mono PCM and pixel surfaces; see [five device families](06-hal-device-families.md) | HAL, Patchbay, surface modules, MSP |
| Services | requests/completions, source and destination ranges, storage handle, valid/ready range, stop/retire, publication | HAL storage, stream, recorder, loader |
| Modules | target ABI, sections/relocations, direct/context and mutable block bindings, state, lifecycle, resources, imports/exports | Module packer, linker, kernel, engine |
| Timing | per-entry inclusive upper bounds and workload limits, SRAM closure, per-core admission, service cadence, IRQ/DMA assumptions, overrun and qualification evidence | All runtime entries, HAL, compiler/emulator, planner |
| Applied state | typed control requests, applied result, session revision, independent view projection and feedback | UI surfaces, Lua, engine, network |
| Project and catalog | stable identities, asset references, schema/version, prepared images and load operations, deployment generation | Editor, file service, loader, persistence |
| Distributed transport | channel format, writer/time slot, epoch and effective frame, payload ordering/lead and failure semantics | TDM HAL, remote endpoints, controller/workers |

The 32 existing module briefs are inputs, not frozen signatures. Existing [shared firmware contracts](../contracts/README.md), [audio-buffer decisions](../architecture/02-memory-buffers-and-clock.md) and [native-module ABI direction](../architecture/03-native-modules-and-linking.md) need one consistent version before dependent implementations publish binary interfaces.

## PC-first development model

The intended target is roughly **90% of behavioral development on a PC**, with the same portable implementation exercised in a native executable before rebuilding for MCU targets. This is a development strategy, not a measured percentage or a promise that hardware work takes only 10% of time. Native code should have no hidden dependency on a board's I/O registers, OS devices or clock speed. The real HAL is replaced by a deterministic host adapter or by an OS adapter implementing the same contract. Use a controllable audio frame clock rather than wall-clock sleeps in functional fixtures.

```mermaid
flowchart LR
  S[Portable source + common fixtures] --> N[Native PC: fast unit and integration tests]
  S --> W[WASM: same functional fixtures and interactive UI]
  S --> C[MCU cross-build: section sizes and native package audit]
  C --> E[Target CPU emulation: execute linked bytes]
  C --> H[Physical HAL bench: timing, pins, bus, storage and clock]
  N --> R[Compare events, samples and state]
  W --> R
  E --> R
  H --> R
```

Use the native executable as the fast reference runner; WASM for portability and UI; cross-compilation/link audits for capacity/ABI; emulation for actual target instructions; physical hardware only where its physical properties matter. None establishes everything. The previous R164/R178 common player is a useful starting reference, not a requirement to retain its exact internal layout. Keep the 32-frame architecture baseline distinct from older lab fixtures with 48/64/480-frame jobs.

For timing, begin with a reference Per Block job, a bounded Round Robin job and callable library stub. Inject returning overruns, queue-full results, service deferrals and true missed deadlines; test independent core lists, coherent block bindings and no hidden blocking. Audit actual target binaries, bound loops/workload/call closure, emulate instruction paths and calibrate conservative target bounds with real IRQ/DMA/bank contention. A synthetic host clock or instruction count is not physical hard-real-time proof. [Execution and timing](../architecture/08-module-execution-and-timing.md).

## Deterministic fixtures by capability

| Capability group | PC / WASM virtual peripheral or test double | Shared conformance assertions | Physical residual work |
| --- | --- | --- | --- |
| Boot and discovery | virtual board tree, duplicate addresses, spacer holes, missing profiles, reset and serial model | correct path identity, explicit missing/blocked state, prepared plan selection, no implicit transport start | actual mux addressing/IRQ/reset, power and USB boot envelope |
| Clock, shared arenas | deterministic frame generator, fixed physical ring cells, synthetic late jobs | past/current/future semantics, wrap, preserve prepared data, stable reference, complete publication and epoch | real DMA lead and jitter, IRQ/cross-core/cache behavior |
| TDM and distributed modulation | virtual wire, several independent clocks/nodes, configurable loss/lead | same intended frame labels and payload, no remote pointer, local/remote effective frame match | BCLK/FS signal integrity, lane ownership/hi-Z, loaded timing |
| I²S / codec / analog | fake codec register model + independent PCM endpoints | clock/reset/arm/mute sequencing, channels/slot config, repeated codec addresses, gain/format | actual TLV320AIC3101 setup, loopback, ADC arm and analog quality, simultaneous codecs |
| USB device composite | fake host/controller, descriptor fixtures, queue packetizer and host reconnect | correct interface/cable count, CDC/MIDI/audio/MSC separation, detach and restart | real enumeration, role/CC/VBUS, endpoint/isochronous bandwidth, suspend/resume |
| USB host | synthetic hub descriptors, MIDI/UAC/MSC/HID class reports, multiple devices, bulk/isochronous load model | endpoint identities, class dispatch, format/packets, completion, reconnect | selected native/PIO host, VBUS/power, simultaneous hub traffic and real device quirks |
| MIDI adapters | captured ordered byte/packet streams, serial running status, USB cable roles | Note On velocity zero vs Note Off, short System messages, channel/port identity, release pairing | actual UART/PIO timing, optocoupler and USB transfer rates |
| HID | mouse deltas, keyboard rollover/repeat, absolute and relative touchpad descriptors, gamepad/XY pad | preserve event identity/range/time, absolute vs relative behavior, disconnect releases | real descriptor diversity, browser permissions, report rates, multitouch support |
| HID-to-modulation | deterministic axis/contact replay at multiple rates | exact CC/pitch ranges, center/reset, curves and smoothing, no per-sample device queries | physical device jitter and feel; compare browser event vs raw HID modes |
| CV/Gate | synthetic ADC codes and scheduled edge trace | voltage conversion parameters, note/gate/clock mapping, calibrated range semantics | voltage/current/protection, thresholds, drift, pitch calibration |
| SD/USB/flash/file/IndexedDB | memory and disk adapters, synthetic stalls, media removal, quota/late completion | same bytes/metadata, valid range, prime before start, selected underrun and persistence behavior | bus timing, flash erase/XIP, card/stick service latency, quota/browser API differences |
| Display and inputs | simulated OLED framebuffer, ST7789 RGB565 RAM, independent RGB sinks, GPIO/expander bounce | frame/pixel mapping, button edges, held gesture/step ownership, independent instances | pin conflicts, contrast/brightness, bus timing, LED current, actual visible output |
| Surface protocols | APC emulator and captured physical lamp/gesture traces, virtual P85, HAT, HID | same actions, independent views, scoped release, actual applied state and feedback | controller-specific cable/LED/SysEx and hardware feedback |
| Patchbay/mixer | graph with virtual sources, MIDI, mono/stereo test tones, before/after taps | order, exact routes, wet/dry, send/return sharing, mute vs panic, active prepared routes | real I/O skew and throughput only |
| Sequencer/automation | action script with exact frame timestamps and edits | event ordering, loops, seek policy, clock, step follow, capture/overdub/undo | external MIDI/CV clock timing and real scheduler margins |
| Instruments/FX | generated/captured PCM and event inputs; shared wavetable; independent reference | numerical parity best effort, voices/releases, modulation, state, sample windows and tails | deadlines, polyphony, cache/memory placement, bus contention |
| Storage/media/tape | known WAV/SF2/DS fixtures, fake read/write delays and failed loads | asset identity, source cursor, prefetch, print/replay/overdub/undo, file exchange | physical sustained reads/writes, storage removal, recording durability |
| Lua / native ABI | direct/context-linked test modules, explicit lifecycle, console script with runtime removed | same API outputs, no mandatory interpreter in sample loop, no dependency left after unload | section/heap/stack size, target relocation and real runtime cost |
| Deployment | simulate board graph, flash catalog, per-node image/load plan; SWD probe model | explicit ranges and bindings, required resources, init/start readiness, no planner on worker | actual SWD reset/load/start of three workers, supported flashless boot; electrical and timing |
| Network / remote sessions | paired local processes/tabs, deterministic delay/drop/reconnect | ordered actions, scoped release and independent playback, local-only mode | Wi-Fi/USB/BLE conditions, OS and browser permission/lifecycle, real LAN timing |

Fixtures should be runnable without attached equipment, network or audio output by default. Use synthetic digital audio and existing traces for most tests; no microphones or speakers needed for ordinary conformance. Reserve the existing lab bench for explicit assigned qualification, following [AGENTS.md](../../AGENTS.md) and [BENCH.md](../../labs/environment/BENCH.md).

## Interface handoff record for each future work item

A development item can cite H/M capability IDs and specify: contract revision; input/output schema; board/profile variants; portable sources; native/WASM tests; mock/real HAL adapters; physical checks still needed; linked code/state/stack/heap budget; open dependencies; acceptance evidence and exact revision. Record negative or unavailable results. Do not equate an offline screenshot, simulator or ARM object size with hardware qualification.

## Five practical integration examples (not ordered work packages)

1. **USB mouse → synth:** H23/H30/H31 → M43 → M27 or M14/M13 → M51. The browser XY simulator and native raw-input adapter consume the same mapping contract. No physical mouse needed to test the FM parameter behavior.
2. **P85 plus APC plus LCD:** H24/H49/H50/H44/H46/H47 → M39/M40/M45/M42 → M38 → M13/M30. Different physical and virtual views act on one applied state, not independent songs.
3. **Record and replay:** H14/H18/H35/H39 → M20/M78/M77/M79 → M80/M82. Run with an input WAV and synthetic media latency before actual microphone and SD checks.
4. **Compute extension:** H60/H63/H21 → M09/M10/M02/M05/M11; M51 or M61 on workers. Build and verify per-node memory plans on PC; SWD deployment and physical TDM are separate checks.
5. **Headless Pi with no network:** H37/H24/H18/H44/H46 as fitted → portable session, rack, sequencer and tape. Start from stored plan; no browser, Wi-Fi or display is a prerequisite. A remote UI can be added later without a second player.

These examples show why we should establish independent interfaces and reuse source rather than develop one monolithic embedded firmware per device. The later development plan can now select slices, prerequisites and owners without silently narrowing the complete capability scope.
