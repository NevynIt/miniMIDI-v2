# MIDI routing and processing

**Goal:** complete the stateful routing, filtering and transformation engine from Jill's original design, with an explorable configuration and event flow. Follow [shared guidance](../AGENTS.md).

**Scope for discussion.** [Midnight Glass](../ORCHESTRATION.md#midnight-glass) places immediate harmony, routing and MIDI Learn here. Separate surfaces recognise device gestures. Explore the old timing hooks by completing a trigger that lacks a release or requesting a timed action from a simulated sequencer. The sequencer owns the live arp and timed note echoes. See the [MIDI review](../orchestration/REVIEW.md#midi-processor).

## Original work

Read [src v0/miniMIDI.md](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md) and [src v0](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0): `process_msg.cpp`, `process_cmd.cpp`, `data_types.h`, MIDI and configuration code. The later [mod_USB_MIDI.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_MIDI.cpp) is a placeholder, not a completed replacement for the older engine.

## Full experiment

Recover rulesets, matching, state variables, routing, filtering, transformations and control actions. Develop practical channel/note/velocity processing, multiple endpoints and virtual paths, ruleset changes and useful combinations of rules. Handle held-note releases and feedback routes deliberately. Choose the internal event/API model while distinguishing endpoint, cable and channel.

Provide transport-independent processing and enough byte/packet handling to exercise supported MIDI messages realistically. Physical devices are optional; simulated endpoints should make the whole engine usable. Reuse original scheduling/control hooks through suitable local examples without waiting for the sequencer or synth labs.

The web workbench should edit routes/rules/state, inject or replay event streams, show input/output and explain rule decisions. Include musically meaningful scenarios, not only a fixed transpose demonstration.

Test the rules and their interactions, note lifecycle during configuration changes, message handling and loop/resource limits. Explain original concepts, recovered functionality, changes and Pico adapter needs. Deliver the coherent processor and its exploration tools; expose any unsupported message classes or unfinished actions honestly.
