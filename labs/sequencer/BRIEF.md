# Sequencer, loops and timed control

**[RP2350 target and planned 8 MiB PSRAM](../orchestration/rounds/TARGET.md)** · Schedule native and VM program choices uniformly. Preparation can happen early, activation depends on a cue actually being played. Follow the [jump decision](SCOPE.md).

**Goal:** complete Jill's musical sequencing and looping-control ideas, reusing the older engine and extending the later scheduling work into a usable standalone C++ module. Follow [shared guidance](../AGENTS.md).

For the design discussion, see the [shared orchestration goals](../ORCHESTRATION.md), [proposed sequencer experiment](SCOPE.md) and [sequencer review](../orchestration/REVIEW.md#sequencer). Explore the live arpeggiator, timed note echoes and automation here. The [Patchbay](../patchbay/BRIEF.md) connects ports. DSP-VM covers both [generating a chord](../dsp-vm/SCOPE.md#midi-signal-processing) and playing it through an instrument.

## Original work

Read [src v0/sequencer.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/sequencer.cpp), its related types and [src v0/miniMIDI.md](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md). Compare [mod_Sequencer.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Sequencer.cpp) and its header: the later callback queue is only part of the musical experiment.

## Full experiment

Develop musical time/tempo, event scheduling, sequence slots/tracks, looping, transport controls, cancellation, note-off tracking and timed control/envelopes. Recover useful transformation and playback ideas from the original design. Make tempo changes, simultaneous events, seeking and delayed servicing behave coherently rather than treating the project as a generic timer queue.

Use an injectable clock and event sinks so the engine runs without physical MIDI or a synth. The browser should let Jill construct/edit sequences, run and step playback, change tempo/loops, inspect pending/emitted events and active notes, explore control curves, and save/reload scenarios.

Test complete musical scenarios as well as important boundaries: loops, held notes, cancellation, tempo changes and catch-up behavior. Compare native/WASM results and investigate timing costs where useful. Choose implementation order and data structures independently; do not make a single looping note the finish line.

Explain the recovered concepts, module API, important decisions and Pico timing/resource considerations. The result should be a usable sequencer experiment with broad interactive exploration, not merely a scheduling primitive.
