# MIDI routing and processing lab

**Status:** Brief only; no lab implementation or verification yet.  
**Owned directory:** `labs/midi-processor/`  
**Shared requirements:** [../AGENTS.md](../AGENTS.md)

## Objective

Recover the stateful MIDI routing, filtering and transformation ideas as a deterministic, transport-independent C++ engine. Make every routing decision explainable and replayable, including behavior when configuration changes while notes are held.

## Legacy evidence and starting points

Baseline: original miniMIDI commit `0554c951f9e52ea1ed30e5dffdb40c7ba37192d5`.

- [src v0/miniMIDI.md](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md): the original ruleset, matching, state-variable and transformation design, including virtual loopback paths and the possibility of routing loops.
- [process_msg.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/process_msg.cpp), [process_cmd.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/process_cmd.cpp), and [data_types.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/data_types.h): older implementation starting points to audit against that design.
- [mod_USB_MIDI.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_MIDI.cpp): empty initialization/tick methods in the later modular tree. Do not mistake them for a completed replacement of the older rules engine.

## Scope and boundaries

Define a normalized MIDI 1.0 event, source/destination identity, logical timestamp, bounded payload ownership, rule ordering and output semantics. Implement routing, filtering, channel remapping, transposition, velocity handling and a small explicit stateful-rule model. Clearly distinguish endpoint, USB virtual cable and MIDI channel.

Specify matching order, multiple matches, state updates, rule replacement and note-off correspondence. Decide how duplicated notes, suppressed events, velocity-zero note-ons and transformation changes affect release tracking. Bound fan-out and routing-loop work; resource exhaustion must be visible.

Transport parsing is an adapter: support deterministic byte/packet fixtures where useful without tying the core to TinyUSB, UART, a browser device or firmware modules. Declare the supported system-message and SysEx behavior and bounds. Unsupported MIDI 2.0/UMP or unimplemented MIDI 1.0 cases must be identified, not silently misparsed.

Sequencing, audio generation, Lua and persistent configuration are separate labs. Use mock endpoints, local rules and event fixtures. Real Web MIDI is optional and cannot be required for testing.

## First working slice

Inject note events from two mock sources, apply one filter and one transpose/remap rule, and capture exact outputs in a native test. Run the same engine in a WASM route explorer. Change the rule while a note is held and demonstrate the declared release behavior.

## Web workbench

Provide source/event injection, editable routes/rules, an endpoint diagram, input/output event tables and per-event decision traces. Show bounded loop/fan-out errors and state changes. Export complete rules, starting state and event stream for replay without physical instruments.

## Acceptance checks

- Golden input/output event streams for every supported rule, rule ordering and multiple-match case.
- Note-on/off correspondence under transposition, remapping, fan-out, held-note configuration changes and stop/reset.
- Velocity-zero note-ons, range boundaries, unsupported messages and oversized payloads.
- Running status, interleaved real-time bytes and malformed/truncated transport input for any adapter that claims to support them.
- Feedback routes and queue exhaustion terminate under declared budgets and report loss or rejection.
- Deterministic state transitions and exact native/WASM event and trace parity.
- No hot-path allocation or blocking output; bounded processing cost and capacity are documented.

## Pico handoff and completion

Provide input/output callback or queue contracts, event lifetime rules, transport adapter requirements and resource estimates. Keep endpoint counts configurable instead of reproducing an old hardware limitation. Document remaining transport/hardware validation and an integration path that does not require the sequencer or synth. Apply the shared completion requirements.
