# Sequencer, looping and timed-control lab

**Status:** Brief only; no lab implementation or verification yet.  
**Owned directory:** `labs/sequencer/`  
**Shared requirements:** [../AGENTS.md](../AGENTS.md)

## Objective

Develop a deterministic C++ event sequencer with explicit musical-time, loop and cancellation semantics. Recover the older sequencing and looping-control ideas without requiring a MIDI router, audio engine or real clock. The browser should let the user inspect exactly what happens at timing boundaries.

## Legacy evidence and starting points

Baseline: original miniMIDI commit `0554c951f9e52ea1ed30e5dffdb40c7ba37192d5`.

- [mod_Sequencer.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Sequencer.cpp) and [mod_Sequencer.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Sequencer.h): a basic timestamped callback queue, not a complete musical sequencer.
- [src v0/sequencer.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/sequencer.cpp) and [src v0/miniMIDI.md](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md): older BPM/PPQ, sequence-slot, looping-envelope and note-off-tracking ideas to investigate.

Do not treat the later module's short queue implementation or the older design specification as proof that all those features were implemented together.

## Scope and boundaries

Define integer/rational musical time, conversion to logical execution time, stable ordering for simultaneous events, tempo changes, start/stop/seek, repeat boundaries, cancellation and reset. Avoid using browser wall-clock scheduling as the reference model.

Implement a bounded scheduler and a small sequence/loop model with typed events rather than serialized host callbacks. Track notes produced by this sequencer so cancellation and stopping can release them according to a documented policy. Handle repeated identical pitches and multiple destinations deliberately.

Add a minimal timed control/envelope lane after basic event loops work. These are control-rate events/values; per-sample synthesis envelopes belong in synth-engine. State what happens to past-due events after a long scheduling gap, and bound catch-up work rather than allowing an event storm.

Use a mock event sink and injected clock. MIDI transport, routing rules, audio playback, file-format import and a full DAW/editor are not prerequisites. External MIDI clock synchronization is a separately scoped extension.

## First working slice

Schedule a short note sequence with a loop, advance a virtual clock in irregular increments, and verify exact emitted events. In the WASM timeline, step across a loop boundary and stop while a note is held. Make that scenario exportable for native replay.

## Web workbench

Show tracks, note/control events, musical and execution time, the playhead, pending queue, active notes and emitted events. Provide step/run/pause, tempo change, seek, loop controls and delayed-service injection. Separate display animation from the C++ logical clock. Export the entire scenario and expected event trace.

## Acceptance checks

- Stable same-time ordering and exact events at start/end/loop boundaries.
- Tempo changes without cumulative drift relative to an independent reference calculation.
- Stop, pause, cancellation, seek and reset while notes are active, with explicit release behavior.
- Repeated notes, multiple tracks/destinations, empty or zero-length loops, invalid tempo and capacity exhaustion.
- Large time jumps, late service, rollover boundaries and bounded catch-up policies.
- Identical outcomes for different clock-advance chunk sizes wherever the declared semantics require it.
- Exact native/WASM trace parity, including control lanes and error reporting.

## Pico handoff and completion

Document clock resolution, event capacity, per-step work limits, synchronization assumptions and ownership of event payloads. Keep allocation out of the bounded scheduling path and identify operations that belong in setup/control work. Do not infer physical MIDI jitter from virtual-time tests. Apply the shared completion requirements and distinguish this reusable scheduler from a completed product sequencer.
