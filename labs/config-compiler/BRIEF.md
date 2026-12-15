# Configuration compiler and package lab

**Status:** Brief only; no lab implementation or verification yet.  
**Owned directory:** `labs/config-compiler/`  
**Shared requirements:** [../AGENTS.md](../AGENTS.md)

## Objective

Turn readable configuration into a documented, portable binary package with inspectable symbols, references and validation. Separate the host authoring/compiler tool from a small embedded-facing validator/loader. Reconsider the legacy language where simplification improves clarity; do not silently pretend a new format is backward compatible.

## Legacy evidence and starting points

Baseline: original miniMIDI commit `0554c951f9e52ea1ed30e5dffdb40c7ba37192d5`.

- [todo.md](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/todo.md): the principal language/compiler/linker design notes, including packages, labels, references, padding, Lua expressions, custom assembly blocks, and proposed reference/label tables.
- [src/ast/](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/ast): parser infrastructure to investigate, not proof of an end-to-end configuration compiler.
- [mod_config.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_config.cpp): a potential legacy consumer whose pointer and storage assumptions must not dictate the portable package ABI.

The source establishes a design to recover. It does not establish that the full language, linker and loader are complete or tested.

## Scope and boundaries

Write a language specification for a deliberately small useful subset. Define source parsing, typed intermediate representation, diagnostics with source spans, deterministic serialization, symbol resolution, relocations and loader validation. Specify sizes, byte order, alignment, versions, limits and integrity policy. Packages must not contain desktop addresses or native C++ layouts.

Support literals, named packages/objects, labels and explicit references first. Specify duplicate/unresolved symbols, reference bounds, forward references, cycles and deterministic ordering. The loader must validate input before publishing usable objects. Keep the compiler's richer memory needs separate from the embedded loader's bounded profile.

Lua evaluation and embedded DSP assembly are optional later extensions, disabled or explicitly rejected until implemented and tested. Do not execute arbitrary host code while importing configuration. The package format proposed here is a lab format, not a unilateral replacement for v2 firmware contracts.

Use a local parser and tiny consumer fixture initially. The parser-engine, Lua, DSP VM and object-store labs are optional integration candidates; none should block this work.

## First working slice

Compile a package with two named objects and one forward reference. Validate/load it through the small C++ consumer, compare expected bytes and resolved references, and expose the same pipeline in a WASM editor. Demonstrate a malformed source and a corrupted binary being rejected with useful diagnostics.

## Web workbench

Provide source editing, a pipeline view, diagnostics linked to source spans, symbols/references, a byte inspector and decoded package structure. Show which stage produced each error. Export source, binary and build/options manifest; support repeatable round trips without embedding machine-specific pointers.

## Acceptance checks

- Hand-reviewed golden binaries in addition to round-trip tests.
- Boundary integers, strings/escapes, alignment, empty and maximum-sized fields, and deterministic output.
- Duplicate/unresolved symbols, forward references, allowed/disallowed cycles, excessive counts and relocation overflow.
- Truncated/corrupted input, unsupported versions and out-of-bounds references rejected by the loader without partial publication.
- Seeded/fuzzed source and binary inputs with documented time/memory limits.
- Exact native/WASM package-byte and diagnostic-location agreement for the supported subset.
- A standalone consumer example that needs neither the compiler nor the browser at runtime.

## Pico handoff and completion

Document a host-tool versus embedded-loader split, loader storage requirements and ownership rules, and how a later object store or DSP VM could consume the result. Cross-build the embedded-facing slice when tooling is available; fitting the complete compiler/editor on the Pico is not required. Explain retained and rejected parts of the old language and provide migration notes for any intentionally incompatible changes. Apply the shared completion requirements.
