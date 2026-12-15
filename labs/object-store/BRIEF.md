# Persistent object-store lab

**Status:** Brief only; no lab implementation or verification yet.  
**Owned directory:** `labs/object-store/`  
**Shared requirements:** [../AGENTS.md](../AGENTS.md)

## Objective

Investigate a compact persistent configuration-object store with clear update, reference and recovery semantics. Develop against a realistic simulated flash backend on the PC and in WASM. The goal is not to create a general filesystem, but to learn whether the original object-storage approach can be made reliable and maintainable.

## Legacy evidence and starting points

Baseline: original miniMIDI commit `0554c951f9e52ea1ed30e5dffdb40c7ba37192d5`.

- [mod_config.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_config.cpp): variable-sized flash objects, invalidation/replacement, pointer-fixing logic, a 32-bit pointer assumption, and an explicitly unimplemented defragmentation path.
- [mod_config.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_config.h): configuration API and type registration starting points.
- [todo.md](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/todo.md): related configuration-package and linking ideas; these are design notes, not a finished storage format.

## Scope and boundaries

Define named/typed objects, create/read/update/delete, capacity reporting, reference handling, reopen/recovery, and compaction. Specify versioning, integrity checks, update visibility, and what must survive each interruption point. Include a read-only inspection/recovery tool.

Model erase granularity, program granularity, erased state, one-way programming transitions, capacity and injected failures. Do not treat unconstrained writes to a RAM vector as flash validation. Make the model configurable and record exactly which failure assumptions it covers, including partial programming at the chosen granularity.

Replace persisted native pointers with validated offsets or IDs. Define how object references remain valid across replacement and compaction, and reject dangling/out-of-range references. Decide which operations are atomic and what happens when there is not enough workspace to compact. Report wear-related counters without claiming a physical endurance guarantee.

The storage core accepts opaque bytes and metadata. Configuration syntax, Lua, firmware flash drivers, and the full package compiler are separate concerns. Use small local object/reference fixtures; no sibling lab is required.

## First working slice

Create an object, replace it, interrupt the replacement at each modeled write boundary, reopen the simulated device, and show that the recovered state matches the stated commit semantics. Run this natively and from a WASM flash-map explorer before adding compaction.

## Web workbench

Show sectors/pages, live and obsolete records, free space, reference links and operation history. Allow create/update/delete, compact, reset/reopen, capacity changes and power-cut injection. Export both flash-image bytes and the seeded operation trace; imported images must be validated before inspection.

## Acceptance checks

- Empty, full, nearly full, repeated update/delete, maximum object size, invalid identifiers and corrupted headers/lengths.
- Reopen produces the documented committed state after every modeled interruption point in update and compaction.
- Reference integrity across replacement/compaction; malformed, cyclic or dangling references have explicit handling.
- A model-based comparison against a simple in-memory reference store for generated operation sequences.
- Native/WASM agreement for persistent bytes and recovery results, independent of host pointer width.
- No out-of-bounds scan or infinite recovery loop on arbitrary images; bounded resource exhaustion behavior.
- Explicit negative tests proving that the backend rejects invalid programming/erase operations.

## Pico handoff and completion

Document the backend interface, geometry assumptions, RAM scratch space, blocking operations and recovery bounds. Real flash execution restrictions, interrupt/multicore coordination, actual power-loss behavior and endurance remain hardware-integration work. Compaction is control-plane work, not an audio callback activity. Provide a failure matrix and explain whether reuse, simplification or replacement of the legacy design is justified. Apply the shared completion requirements.
