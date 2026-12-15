# USB descriptor tooling lab

**Status:** Brief only; no lab implementation or verification yet.  
**Owned directory:** `labs/usb-descriptors/`  
**Shared requirements:** [../AGENTS.md](../AGENTS.md)

## Objective

Reimplement the useful descriptor-generation ideas as a portable C++ model, generator and inspector that runs natively and in WASM. Produce understandable, validated USB descriptor bytes and firmware-facing source artifacts. This is primarily a host tool; the full editor/generator need not run on the Pico.

## Legacy evidence and starting points

Baseline: original miniMIDI commit `0554c951f9e52ea1ed30e5dffdb40c7ba37192d5`.

- [build_descriptor.py](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/uti/usb_descr/build_descriptor.py) and [tusb_const.py](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/uti/usb_descr/tusb_const.py): the original Python generator/configuration and constants. It includes audio configuration with explicit restrictions; audit assumptions instead of treating generated output as authoritative USB conformance evidence.
- [autogen_usb_descriptors.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/autogen_usb_descriptors.h) and [autogen_tusb_config.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/autogen_tusb_config.h): historical output fixtures to inspect.
- [mod_USB.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB.cpp): firmware-consumption context, not a requirement to depend on the complete application.

The new model/generator/validator must be C++; the old Python may remain an optional comparison tool, not the workbench's hidden implementation.

## Scope and boundaries

Define a typed device/function model, explicit byte encoder, independently checked decoder/validator, diagnostics and deterministic export. Start with a declared USB full-speed profile supporting the selected MIDI, CDC and MSC functions. Build one class at a time; unsupported configurations must be rejected explicitly.

Include a target fixture for **four bidirectional MIDI virtual cables plus one CDC function and one MSC function**. Distinguish functions, interfaces, endpoints, MIDI jacks and cables. This fixture is a goal to validate, not a claim that the old generator or current firmware already supports it correctly.

Validate lengths, interface numbering, alternate settings, endpoint address/type rules, references, string indices and resource constraints against identified specification revisions and a declared controller/stack profile. Do not apply a blanket rule forbidding endpoint reuse across alternate settings where the specification permits it. Add a constrained audio profile only after the baseline is tested, documenting sample-rate/format limits and feedback/synchronization assumptions.

Generated artifacts may include byte arrays, string tables, stack configuration and an allocation manifest. Keep runtime TinyUSB callbacks in a separate example/adapter. Browser inspection is not USB enumeration, class-driver compatibility, electrical compliance or certification.

## First working slice

Generate a minimal MIDI function from a C++ model, decode it with a separately checked path, and display both structure and bytes in WASM. Include a deliberately invalid reference or endpoint allocation that produces a precise diagnostic. Then build the composite target fixture incrementally.

## Web workbench

Provide a function/configuration editor, interface/endpoint/cable map, decoded descriptor tree, byte inspector, validation messages and deterministic source/binary export. Allow importing bytes for inspection without needing a USB device or WebUSB permission.

## Acceptance checks

- Independently reviewed golden descriptors with source/specification references and exact expected bytes.
- Structural decoding and cross-reference validation, not just generator-to-decoder round trips.
- Duplicate or incompatible allocations, invalid lengths/indices, truncated descriptors and unsupported combinations.
- Correct class-specific references and declared limits for each supported profile.
- Exact native/WASM output parity and deterministic regeneration of artifacts.
- Compile a minimal consumer of generated headers; add a pinned stack integration compile check when dependencies are available.
- Record separate pending tests for enumeration and host behavior on physical hardware; do not mark them passed from byte-level tests.

## Pico handoff and completion

Document generated output ownership, flash/RAM requirements, endpoint/controller assumptions, stack version and remaining callback/integration work. Preserve provenance/licenses for copied constants or code. Keep the tool's desktop dependencies out of the generated embedded output. Apply the shared completion requirements, with embedded readiness assessed on the output/consumer rather than requiring the full authoring tool to fit on-device.
