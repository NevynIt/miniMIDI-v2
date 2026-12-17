# MIDI routing and processing

**Goal:** complete the stateful routing, filtering and transformation engine from Jill's original design, with an explorable configuration and event flow. Follow [shared guidance](../AGENTS.md).

**Scope under review with Jill.** The [patchbay connects ports](docs/adr/0002-separate-patching-from-processing.md). Each filter consumes messages and produces an independent output stream. Express the [whole harmonizer](docs/adr/0004-program-the-whole-harmonizer.md) in the filter program, including every note it starts and releases.

**Agreed with Jill.** A program may [inspect a whole window](docs/adr/0005-expose-the-whole-window.md), [share values directly with DSP](docs/adr/0006-share-local-values-with-dsp.md) and [emit MIDI with zero incoming messages](docs/adr/0007-allow-output-without-midi-input.md). Keep Pico costs visible. Use ordinary execution order for programs running sequentially on one core.

**First experiment.** Try MIDI Signal Processing (MSP) on the existing DSP-VM with the same assembly, opcodes and execution flow. Queue actual messages over a short time window, skip empty time positions, run the program and route the output. Input and output buffers can differ in capacity and event count. Measure the result before proposing any VM changes. See the [scope and musical tests](SCOPE.md) and [vocabulary](GLOSSARY.md).

**Under discussion.** Jill proposed an optional [single patch that plays audio and emits MIDI](SCOPE.md#play-the-bass-with-your-voice). A common patchbay for audio and MIDI is a related question. Keep MIDI processing independently usable while exploring both.

In [Midnight Glass](../ORCHESTRATION.md#midnight-glass), the MIDI lab covers patching, filters and Learn. Separate surfaces recognise device gestures and manage displays. Callers can also [bypass MIDI](docs/adr/0003-allow-direct-control.md). Explore the old timing hooks through local examples. The sequencer owns the live arp and timed note echoes.

## Original work

Read [src v0/miniMIDI.md](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md) and [src v0](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0): `process_msg.cpp`, `process_cmd.cpp`, `data_types.h`, MIDI and configuration code. The later [mod_USB_MIDI.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_MIDI.cpp) is a placeholder, not a completed replacement for the older engine.

## Full experiment

Recover rulesets, matching, state variables, routing, filtering, transformations and control actions. Use the original concepts as behavioural tests. Explore expressing them in DSP assembly. Develop practical channel/note/velocity processing, multiple endpoints and virtual paths, ruleset changes and useful combinations of rules. Handle held-note releases and feedback routes deliberately. Choose the internal event/API model while distinguishing endpoint, cable and channel.

Provide transport-independent processing and enough byte/packet handling to exercise supported MIDI messages realistically. Physical devices are optional; simulated endpoints should make the whole engine usable. Reuse original scheduling/control hooks through suitable local examples without waiting for the sequencer or synth labs.

The web workbench should let a musician connect ports, edit filter programs and state, inject or replay event streams, inspect input and output buffers separately and explain processing decisions. Demonstrate a chain of filters, a chord that omits its input pitch and a connected filter switching from passthrough to harmony during a held note.

Test the rules and their interactions, note lifecycle during configuration changes, message handling and loop/resource limits. Explain original concepts, recovered functionality, changes and Pico adapter needs. Deliver the coherent processor and its exploration tools; expose any unsupported message classes or unfinished actions honestly.
