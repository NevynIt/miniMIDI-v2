# miniMIDI Labs

Independent C++ experiments recovered from the original miniMIDI project, developed on a PC, explored through WebAssembly, and designed for later Pico integration.

**Current state: twelve briefs plus a portable starter template.** The experiments themselves are not implemented. The starter includes C++ example code, build presets, tests and a browser workbench scaffold; native checks have passed, while WASM/browser/Pico validation remains pending. No development agents have been launched by creating these files.

## Purpose

Complete, simplify, or reimplement each idea in isolation. The outcome may be a reusable module, a well-supported design decision, or a documented finding that the idea should not be carried forward. Preserving old code is not the objective; understanding and validating its useful ideas is.

```text
                  One portable C++ implementation
                              |
                +-------------+-------------+
                |             |             |
             Native PC       WASM       Pico adapter
           tests / tools   interactive   cross-build,
           / benchmarks    workbench     then hardware
```

The web workbench must execute the real C++ implementation. JavaScript or TypeScript may provide controls, rendering, browser integration, and file handling, but must not silently replace the algorithm under investigation.

## Experiments

Every experiment begins with its own `BRIEF.md`. All are currently **briefed, not implemented**.

| Directory | Question to investigate | Web workbench |
| --- | --- | --- |
| [fixed-point](fixed-point/BRIEF.md) | Can the numerical layer be correct, explicit, and economical? | Formats, arithmetic, rounding, overflow, error plots |
| [dsp-vm](dsp-vm/BRIEF.md) | Is a small programmable DSP instruction engine worthwhile? | Assembly, disassembly, registers, stepping, execution budgets |
| [synth-engine](synth-engine/BRIEF.md) | Which synthesis and modulation primitives are reusable? | Waveforms, envelopes, filters, voices, listening and rendering |
| [audio-buffers](audio-buffers/BRIEF.md) | Can audio ownership and scheduling remain correct under drift and delays? | Buffer timeline, clock simulation, TDM frame layout, fault injection |
| [object-store](object-store/BRIEF.md) | Can configuration objects survive updates, compaction, and interrupted writes? | Flash map, references, fragmentation, power-loss simulation |
| [config-compiler](config-compiler/BRIEF.md) | Can readable configuration become a portable, validated binary package? | Source, diagnostics, symbols, relocations, binary inspector |
| [parser-engine](parser-engine/BRIEF.md) | Which parts of the grammar/parser experiments justify a small reusable library? | Grammar, parse tree, spans, trace, bounded regex experiments |
| [lua-runtime](lua-runtime/BRIEF.md) | Can Lua bindings and binary packing form a bounded control environment? | Console, binding inspector, pack/unpack, resource limits |
| [midi-processor](midi-processor/BRIEF.md) | Can routing, filtering, and transformations have precise observable semantics? | Event injection, route view, rule trace, before/after events |
| [sequencer](sequencer/BRIEF.md) | Can musical scheduling and looping be deterministic and bounded? | Virtual-time timeline, tempo, loops, generated events |
| [usb-descriptors](usb-descriptors/BRIEF.md) | Can a C++ tool generate and independently validate USB configurations? | Function editor, endpoint map, decoded bytes, export |
| [diagnostics](diagnostics/BRIEF.md) | Can diagnostics be useful without disrupting the work being diagnosed? | Filtering, sinks, queue occupancy, overload and failure injection |

**Selected first experiment: synth-engine.** Its [START_HERE.md](synth-engine/START_HERE.md) asks the first agent to validate the starter, then build a native/WASM oscillator-and-envelope workbench. Other labs remain independent; none is a prerequisite.

## Standard starter

Use [the template](_template/README.md) for the standard layout, native/sanitizer/WASM presets, test fixtures, browser bindings and local tools. It is copied, not linked as a shared runtime. The sample gain operation is plumbing, not an experiment implementation.

```sh
# From the repository root; preview first, then explicitly copy one lab:
python3 labs/tools/new_lab.py synth-engine
python3 labs/tools/new_lab.py synth-engine --apply
```

Existing briefs are preserved; other collisions are refused. Generated build files and caches are excluded, and the destination verification record starts unverified. The first synth assignment explicitly allows reusable template/initializer fixes before experiment work. See the [preparation evidence](_template/docs/verification.md) for what has actually been run.

## Give one lab to one agent

Read [AGENTS.md](AGENTS.md), then the selected brief. A suitable assignment is:

> Work only in `labs/<lab-name>/`. Read `labs/AGENTS.md` and your `BRIEF.md`. Audit the referenced legacy experiment, decide what to retain or reimplement, and deliver a portable C++ library with native tests, an interactive WASM workbench, documented behavior, and Pico porting evidence. Start with one end-to-end feature. Use fixtures or test doubles rather than waiting for another lab. Do not integrate into the firmware or edit other labs. Report commands actually run, remaining limitations, and what was learned.

Use a separate branch or worktree for each agent. Shared files and repository-wide CI changes need a separately agreed change; agents should not compete to rewrite this index or shared instructions.

## Independence and possible future connections

These are possible integrations, **not current build dependencies or agreed interfaces**:

```text
fixed-point ------> DSP VM / synth
parser-engine ----> config compiler / Lua packing
config compiler --> package consumer / object store
MIDI processor ---> sequencer / synth
synth / DSP VM ---> audio buffers
```

A lab owns its interface and test fixtures first. Agree and version a narrow contract before introducing a real cross-lab dependency. Do not invent a shared kernel, application singleton, orchestration service, or mandatory framework.

## Deliverables and evidence

Each agent creates a standalone CMake project under its lab, with a default C++20 core, native tests and benchmarks, a WASM adapter, a web workbench, and documentation. The detailed requirements and suggested layout are in [AGENTS.md](AGENTS.md). Browser interaction should arrive in the first working slice, not after the library is considered finished.

Track evidence separately: **native tested**, **WASM tested**, **Pico cross-built**, and **hardware verified** are different claims. A browser demo does not prove numerical correctness; a cross-build does not prove timing, DMA, USB enumeration, or power-failure behavior on a real device.

Host-side tools, such as a compiler or USB descriptor generator, need a portable embedded-facing output or loader; the entire editor or compiler need not fit on the Pico.

## Source baseline

Legacy references in the briefs are pinned to [NevynIt/miniMIDI at `0554c951f9e52ea1ed30e5dffdb40c7ba37192d5`](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5). Treat source, comments, historical benchmark notes, and commit messages as evidence to investigate, not proof that the snapshot still builds or passes tests. Record any different revision used.

The old audio design presentations and spreadsheet are additional investigation material, not evidence already reviewed by this scaffold. The audio-buffers brief identifies them explicitly.

These labs are separate from [firmware development](../firmware/README.md). Nothing here changes the current hardware, firmware contracts, boot design, or production build. Moving a result into miniMIDI v2 requires a later integration decision and appropriate target validation.
