# DSP virtual machine

**Goal:** complete Jill's programmable DSP engine and its authoring/debugging experience, preserving the useful instruction and wave-processing ideas. Follow [shared guidance](../AGENTS.md).

**Performance scope.** [ADR 0016](docs/adr/0016-synthesis-in-patches.md) places instruments, synthesis and effects in the patch runtime. [Midnight Glass](../ORCHESTRATION.md#midnight-glass) explores the handoff from routed events to that runtime. See [events, values and audio](../orchestration/BUFFERS.md) and the [DSP review](../orchestration/REVIEW.md#dsp-vm). The existing [DSP scope](SCOPE.md) and decisions still apply.

## Original work

Start in [src/dsp](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp): `exec_asm.h/.cpp`, `wave_opCodes.h`, `wave_script_wave.h`, `wave_logic_wave.h`, `wave_logic_base.h`, and related operators. Read [todo.md](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/todo.md) for assembly/configuration ideas. Distinguish the dedicated DSP interpreter from Lua.

## Full experiment

Finish a coherent instruction set and execution model covering registers/state, indirect data access, arithmetic, branches/calls, tables, buffer operations, DSP primitives and wave lifecycle hooks. Complete the assembler/disassembler and program loading needed to use it. Keep compatibility where useful; explain deliberate encoding or semantic changes. Programs must have defined bounds and failure behavior rather than uncontrolled memory access or endless execution.

Demonstrate meaningful synthesis and processing programs, including composition of native operators and scripted behavior. Reuse the legacy operators and helpers as needed; another lab's completion must not be a prerequisite.

The web workbench should edit programs, inspect/disassemble them, step and run execution, show registers/buffers and display or play the resulting signals. Include reusable example programs beyond a load/gain demonstration.

Test supported instructions and representative programs, malformed inputs and execution limits; compare results and performance with native equivalents where useful. Explain the instruction model, recovered code, changes and Pico-facing runtime requirements. The deliverable is a usable programmable DSP experiment, not just an interpreter skeleton.

## Independence

Develop and run the complete VM with ordinary in-memory sample blocks and local legacy DSP helpers, on PC/WASM. USB streaming, final shared audio buffers and multi-Pico TDM transport are separate experiments, not dependencies. Keep a portable processing API suitable for later integration. Build both [Pico demo UF2s](../AGENTS.md#two-ready-to-flash-demos) offline. Physical benchmarking is optional and requires an authorized bench session.
