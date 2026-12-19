# DSP-VM · Audio and MIDI Signal Processing

**[RP2350 target and planned 8 MiB PSRAM](../orchestration/rounds/TARGET.md)** · Treat indexed [native sampled instruments](../orchestration/rounds/SAMPLER.md) as peers of VM instruments. Keep sources on the card, cache hot regions in PSRAM and isolate time-critical state. Target-specific native module loading is a separate trial.

**Goal.** Author, play and inspect programs that work with audio, ordered MIDI messages or both. Preserve Jill's instruction and wave-processing ideas. Follow [shared guidance](../AGENTS.md).

**Performance scope.** [ADR 0016](docs/adr/0016-synthesis-in-patches.md) places instruments, synthesis and effects in the patch runtime. [Midnight Glass](../ORCHESTRATION.md#midnight-glass) explores the handoff from routed events to that runtime. See [events, values and audio](../orchestration/BUFFERS.md) and the [DSP review](../orchestration/REVIEW.md#dsp-vm). The existing [DSP scope](SCOPE.md) and decisions still apply.

**MIDI Signal Processing (MSP)** is part of DSP-VM. The [MIDI and mixed scores](SCOPE.md#midi-signal-processing) extend the audio investigation. Explore [whole event windows](docs/adr/0022-expose-the-whole-window.md), [shared values](docs/adr/0023-share-local-values-with-dsp.md) and [audio with MIDI output](docs/adr/0024-allow-a-patch-to-emit-audio-and-midi.md). Patchbay connects the public ports.

## Original work

Start in [src/dsp](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp): `exec_asm.h/.cpp`, `wave_opCodes.h`, `wave_script_wave.h`, `wave_logic_wave.h`, `wave_logic_base.h`, and related operators. Read [todo.md](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/todo.md) for assembly/configuration ideas. Distinguish the dedicated DSP interpreter from Lua.

## Full experiment

Finish a coherent instruction set and execution model covering registers/state, indirect data access, arithmetic, branches/calls, tables, buffer operations, DSP primitives and wave lifecycle hooks. Complete the assembler/disassembler and program loading needed to use it. Keep compatibility where useful; explain deliberate encoding or semantic changes. Programs must have defined bounds and failure behavior rather than uncontrolled memory access or endless execution.

Demonstrate meaningful synthesis and processing programs, including composition of native operators and scripted behavior. Reuse the legacy operators and helpers as needed; another lab's completion must not be a prerequisite.

The web workbench should edit programs, inspect/disassemble them, step and run execution, show registers/buffers and display or play the resulting signals. Include reusable example programs beyond a load/gain demonstration.

Test supported instructions and representative programs, malformed inputs and execution limits; compare results and performance with native equivalents where useful. Explain the instruction model, recovered code, changes and Pico-facing runtime requirements. The deliverable is a usable programmable DSP experiment, not just an interpreter skeleton.

## Agreed MIDI and mixed program experiment

Start with the existing audio assembler, runtime and debugger. Compare native and VM execution for a MIDI-only harmonizer, a sink with no signal outputs and a mixed voice-to-bass program. Measure event order, audio fidelity, latency, peak memory and idle work. Use the [independent tests](SCOPE.md#independent-experiment) to guide implementation choices. The [implementation and measurements](docs/midi.md) cover the portable runtime, Studio and the two board builds.

Demonstrate [one key playing a chord](SCOPE.md#one-key-two-results) in Studio and on both Pico targets. Run the harmonizer in assembly. The board returns the generated notes over USB MIDI and plays the same notes through a local instrument over USB audio. Studio can use real and simulated devices and inspect the program's input and output.

The receiving synth applies a [batch of generated notes](docs/adr/0028-use-the-device-buffer-map-for-midi.md#finish-the-list-before-handing-it-over) before its first sample of the tick. Let [Harmony](SCOPE.md#two-keys-one-shared-note) decide when to release a shared pitch and [Vocal Bass](SCOPE.md#play-the-bass-with-your-voice) decide how long a short trigger should sound. Both decisions belong in the assembly examples.

## Independence

Develop and run the complete VM on PC/WASM with in-memory sample blocks, ordered MIDI records and local legacy DSP helpers. Keep USB integration in the board demo adapter. The portable engine can run independently of USB streaming, the final shared audio buffers and multi-Pico TDM transport. Build both [Pico demo UF2s](../AGENTS.md#two-ready-to-flash-demos) offline. Physical benchmarking is optional and requires an authorized bench session.
