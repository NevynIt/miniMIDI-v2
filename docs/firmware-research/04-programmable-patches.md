# Programmable patches on miniMIDI v2

[Firmware recommendation](README.md)

**Current experiment.** The [Patchbay](../../labs/patchbay/BRIEF.md) connects the public ports and orders effects. DSP-VM will compare [MIDI processing](../../labs/dsp-vm/SCOPE.md#midi-signal-processing) in its existing assembly with a native implementation. [Browser authoring](../../labs/orchestration/PLAY.md#bring-the-workshop-with-the-instrument) can prepare groups and install them independently of choosing a sound.

**Earlier comparison design.** Keep an editable patch on the computer and compile it into a compact, versioned package. The package carries an ordered MIDI operation list and a graph of registered synth and effect blocks. The device validates the whole package, then prepares a route table and a native block schedule in a fixed memory budget. The MIDI list is the first compiled instruction format. Add branches and programmable state when a musical rule needs them.

```mermaid
flowchart LR
    Edit["Editable patch"] --> Compile["Host compiler"]
    Compile --> Package["Versioned package"]
    Package --> Transfer["USB transfer or SD import"]
    Transfer --> Validate["Device validates and prepares"]
    Validate --> Stage["Staged in RAM"]
    Stage --> Apply["Apply at musical boundary"]
    Apply --> MIDI["MIDI operations per event"]
    Apply --> Audio["Native DSP per audio block"]
    Apply --> Save["Explicit Save to flash"]
```

## What the earlier projects show

| Source | Evidence | What to carry into v2 |
| --- | --- | --- |
| Original miniMIDI | The build includes Lua, a packer, config storage and an opcode interpreter. Lua initialization attempts to load `boot.lua`. The DSP interpreter dispatches commands with a 2,000-iteration cap and explicit pointer, stack and jump handling. The design notes describe a proposed SD text format with Lua expansion, named packages, references and assembly expressions. The notes describe a plan. The checked-in interpreter and Lua startup provide source evidence for individual pieces. | Keep host expressions, generated tables, portable packages and finite execution. Use file-relative offsets and typed IDs so the same patch can be validated on another board. Measure the cost of the new event and block plans. [Build](https://github.com/NevynIt/miniMIDI/blob/main/src/CMakeLists.txt) · [Lua startup](https://github.com/NevynIt/miniMIDI/blob/main/src/mod_Lua.cpp#L6-L47) · [DSP opcodes](https://github.com/NevynIt/miniMIDI/blob/main/src/dsp/exec_asm.cpp#L55-L92) · [Package design notes](https://github.com/NevynIt/miniMIDI/blob/main/todo.md) |
| Original miniMIDI flash | The config module reads the flash size, scans packed blocks and checks its reserved boundary against the linked image. The format path coordinates the other core and local interrupts. | Define a verified partition for each shipped image and use an explicit flash transaction. [Configuration source](https://github.com/NevynIt/miniMIDI/blob/main/src/mod_config.cpp#L14-L128) |
| GridPico | The architecture describes a bounded route table with per-branch transforms, stable logical bindings, and separate draft, Apply and Save actions. The Pico contract documents a commit-last, two-copy flash scheme and distinguishes host-fixture evidence from open physical save and recovery tests. Current-message routing applies the current transform to both Note On and Off, so switching a transform while a note sounds can separate the two. | Keep typed operations, a revisioned Apply and independent durable Save. Give a whole-patch replacement an explicit note and sustain handoff. [Architecture](https://github.com/NevynIt/gridpico/blob/main/ARCHITECTURE.md#projects-and-live-configuration) · [Current-message routing](https://github.com/NevynIt/gridpico/blob/main/api/local-router.md#current-message-managed-routing) · [Pico persistence](https://github.com/NevynIt/gridpico/blob/main/api/pico-target.md#explicit-session-snapshot) |

## Execution options

| Option | Authoring and runtime | Assessment |
| --- | --- | --- |
| Typed MIDI operations and audio graph | A visual editor or a text file selects operations and connects typed ports. The compiler reduces these to data records. The engine executes a finite list per MIDI event and calls registered DSP kernels per block. | **Comparison baseline.** Fits filters, splits, transposition, channel maps, CC curves, voice presets and effects chains. Compile fan-out, buffer reuse and processing order ahead of activation. Blokas Midihub demonstrates an editor based on MIDI pipelines, and PJRC demonstrates graphical audio patching with generated code and fixed-size audio blocks. These are authoring precedents. [Midihub Editor](https://blokas.io/midihub/) · [Teensy Audio Library](https://www.pjrc.com/teensy/td_libs_Audio.html) · [Audio Connections](https://www.pjrc.com/teensy/td_libs_AudioConnection.html) |
| Domain-specific control bytecode | A small typed program handles the events or control ticks that need conditional logic. Fixed scratch and state, forward-only branches, capped fan-out, sized tables and a bounded timer API make resource use inspectable. | Add if real patches need rules such as a mode-dependent split or a calibrated MIDI pedal curve the list cannot express. Precompute a longest-path cost bound. Count emitted events, scheduled work and queue occupancy as separate resources. |
| Lua or WebAssembly | More expressive and useful for editor-side authoring. Lua exposes instruction-count hooks and garbage-collection controls. Wasmi supports fuel traps. WAMR offers interpreter and AOT build modes. | Host-side Lua is an option if a real editor workflow needs procedural generation. An onboard VM would need its own measured memory, import and execution limits. A fuel trap bounds charged instructions. Host calls, allocation, initialization and audio deadlines require independent measurement. [Lua reference](https://www.lua.org/manual/5.5/manual.html) · [Wasmi fuel implementation](https://docs.rs/wasmi/latest/src/wasmi/engine/config.rs.html) · [WAMR build modes](https://github.com/wasm-micro-runtime/wasm-micro-runtime/blob/main/doc/build_wamr.md) |
| Native or generated native DSP | Ship trusted C/C++ kernels in firmware and use the package to select, connect and configure them. Faust can emit C++ with a block `compute()` entry point and also has an interpreter backend. | **Start with one native synth and one effect.** Evaluate Faust-generated C++ for a particular kernel and target as needed. Its interpreter is a useful DSP bytecode reference. miniMIDI needs target evidence for cycles, buffers and dependency licenses before adoption. [Faust compiler](https://faustdoc.grame.fr/manual/compiler/) · [Faust interpreter](https://faustdoc.grame.fr/manual/embedding/) · [Faust licensing FAQ](https://faustdoc.grame.fr/manual/faq/) |

Compare the earlier per-event plan with a whole-window program, including a window with no MIDI. Use an explicit [one-tick Return](../../labs/orchestration/GRAPH.md#feedback-you-can-see) for public feedback. Private feedback within an instrument can use its own sample delay.

## The package and its owners

These are the initial packaging proposals. The [current split](../../labs/ORCHESTRATION.md#proposed-ownership) assigns live timing to the sequencer and musical transformations to programs.

- **Patch compiler.** Start with a CLI and structured text so the same compiler can later sit behind a graphical editor. Resolve named routes and nodes to stable, versioned IDs, then emit canonical bytes and useful source-level diagnostics. The first instruction format needs only a known operation ID and validated operands per record. Pin the source schema, compiler format and operator registry independently. Keep the editable source and store large samples as separate assets referenced by ID and content digest.
- **Device loader.** Use explicit lengths, offsets, byte order, version and a package checksum even for a USB upload. Validate all sections and bounds before allocation or activation. Confirm board capabilities, node and parameter versions, audio formats, source and destination types, graph cycles, memory, voices, queue use and worst-case fan-out. Recompute resource limits against the device registry. Treat unavailable declared MIDI bindings as pending. Report incompatible DSP/board requirements before Apply. Package data contains IDs, numeric coefficients and byte ranges. Runtime pointers are resolved locally after validation.
- **MIDI and audio engines.** The engines own playback, event, voice and DSP state. The MIDI engine reads an immutable operation plan each dispatch. The audio core owns a preallocated block schedule and its node history. The interface between them carries bounded, timestamped musical events and parameter updates. A storage adapter handles bytes and integrity. Session owns the active revision and publishes Apply and Save status to every frontend.

Budget the event rate as well as the work per event. For instance, an operation list with a per-event ceiling still needs a bounded ingress service quantum, maximum output fan-out and queue policy for releases and sustain. The illustrative audio deadline for 64 frames at 48 kHz is 1.33 ms. The budget must include event application, kernel work, buffer handling and contention from DMA, USB and LED refresh. Use shared compiler/firmware fixtures for encoded packages and deterministic event traces. On each target, record maximum block service time, underruns, note-edge latency and SRAM high-water marks under the maximum admitted load. Derive format limits from those measurements.

## Apply, Save and recovery

| Step | Contract |
| --- | --- |
| Prepare | Validate input in a non-audio task. Allocate and initialize the entire candidate in an inactive bounded arena. Keep the old image usable through any validation, asset or capacity error. For two-plan staging, budget both arenas and the current node state. |
| Apply | For a full patch replacement, test waiting for the affected instruments to report a quiet boundary. Check the expected revision. Keep current connections active during the wait. On timeout, leave the playing plan in place and report the reason. Audio swaps at a block boundary and acknowledges the revision before Session reports it active. Carry the revision across queues and reclaim the previous arena after both consumers acknowledge retirement. Ordinary [matrix edits](../../labs/patchbay/docs/adr/0002-separate-patching-from-processing.md) change connections directly and never wait for key-up. |
| Save | Persist the active revision only on explicit Save. For a small first preset, reserve two erase-aligned flash slots sized for the actual package and independent of firmware updates. Write and verify the inactive record, program its commit marker last and reread it. A durable success refers to the verified committed record. Enter a visible, coordinated stopped state before writing. XIP reads of code and data are unavailable during erase/program, so coordinate cores, interrupts and other flash readers through the Pico SDK and measured board procedures. [Pico SDK flash contract](https://github.com/raspberrypi/pico-sdk/blob/master/src/rp2_common/pico_flash/include/pico/flash.h) |
| Boot | Choose the newest valid supported committed generation. Retain the previous copy after interruption and boot a minimal factory patch when both copies fail. Report corrupt media, unsupported formats and conflicting generations. Maintain an independent boot/recovery entry point. |

**SD and flash serve different use cases.** The Two-slot Base and Four-slot Base route SPI to microSD, and Processing has local flash, PSRAM and a microSD footprint. Use SD first as read-only patch import and a place for larger assets or recording. Copy and validate an imported patch before activation, so card removal leaves a self-contained active patch playing. Later sample/recording streaming needs independent buffers, bandwidth and removal tests. FatFs `f_sync` reduces the loss window during recording, and the FatFs notes document metadata risk if a write is interrupted. When the writable onboard library outgrows two slots, evaluate littlefs for power-loss recovery and wear leveling. Its file updates need sync/close and a correctly implemented block-device `sync`. Its filesystem guarantees still leave the Pico XIP interruption to solve. [Two-slot SD wiring](../../hardware/base-two-slot/interface/base_gpio_map.csv) · [Processing schematic](../../hardware/processing/miniMIDI_Processing_A3.kicad_sch) · [FatFs application note](https://elm-chan.org/fsw/ff/doc/appnote.html#critical) · [littlefs design and API](https://github.com/littlefs-project/littlefs#usage)

**Multiple processors.** Keep a patch source that names logical board roles such as keys, synth and effect. Compile a separately validated plan per role with a shared project identifier and addressed audio/MIDI endpoints. Each Session owns its applied domain revisions. The Base can coordinate a stopped-boundary Apply by sending typed stage, status and activation messages over TDM after commissioning. A missing required owner blocks Apply. A lost acknowledgement triggers readback and reconciliation before playback resumes. Qualify transfer size, fragmentation and scheduling before supporting whole-project package transfer over the runtime message stream. [Session addresses](07-module-interface-decisions.md#typed-sessions-and-addresses) · [TDM transport](08-tdm-peer-transport.md)

## Smallest playable demonstration

```mermaid
flowchart LR
    Piano["Piano and sustain pedal"] --> MIDI["USB MIDI input"]
    MIDI --> Route["MSP transpose +12"]
    Route --> Synth["Built-in oscillator and envelope"]
    Synth --> Effect["Gain"]
    Effect --> Out["Stereo audio output"]
    File["Patch: transpose and gain"] -.-> Route
    File -.-> Effect
```

Compile two presets on the host. One plays an octave higher at a lower gain. The other plays untransposed. Apply each without rebuilding firmware. C4 sounds as C5 in the first preset, and its release follows the same transform. Normalize velocity-zero Note On as a release and exercise CC64 down and up, plus a transposition that moves a note beyond MIDI range. Drop both note edges when the transposition is out of range.

Pass the first milestone when an invalid package leaves the playing preset intact, Apply while C4 or the pedal is held defers until the quiet handoff, SD removal after import keeps the active preset alive, and interrupted flash save restores the last valid preset. Capture the maximum audio block time, queue high-water marks and underrun count at the selected playing load. These are prototype acceptance checks. No target execution is claimed here.
