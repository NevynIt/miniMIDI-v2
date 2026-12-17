# MIDI processor · Midnight Glass

**Design interview in progress.** [Full brief](BRIEF.md) · [Vocabulary](GLOSSARY.md) · [Jill’s recording decision](docs/adr/0001-record-the-routed-input.md)

## What goes into a take

The recorder listens to one port. Every event arriving there goes into the take in order. Change the routing while keeping the instrument's input the same.

| Route to the recording port | CC74 reaching Glass | CC74 in the take |
|---|---|---|
| Local knob | 32 → 96 → 48 | 96 |
| Earlier take and local knob | 32 → 96 → 48 | 32 → 96 |
| Earlier take, local knob and second Pico | 32 → 96 → 48 | 32 → 96 → 48 |

These are incoming controller values. Glass maps them into its Colour range. Observing the last setting cannot reconstruct the performance. An audio recording captures the resulting sound.

## What would make this convincing?

| Check | Evidence to gather |
|---|---|
| Follow a gesture to each destination | Count actual deliveries, including repeats. One duplicate assignment can leave the final setting looking correct. Two deliberate layers must both play. |
| Start from the original material | Read Jill’s rule definitions, input handling and data types. Keep original MIDI bytes, USB packets, source, cable, channel, press and release times, route edits and patch defaults alongside the expected performance. |
| Reproduce a live fault | Replay the same events with a virtual clock in native C++ and WebAssembly. Split processing at a retrigger. Use Playwright to change a rule while a note is held and simulate a panel that echoes its LED updates. |
| Check against an independent score | Compare each destination with the expected events below before comparing the two builds. Count missing, extra and reordered events, unintended feedback and releases delivered to the wrong destination. |

### Starting points in Jill’s work

The [original design](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md#L5-L15) proposes internal return paths and MIDI control of sound and lights. Its [rules](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md#L76-L116) allow several matches, state changes and transformations. [The data types](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/data_types.h#L54-L70) distinguish port, cable, channel and note. At that revision [process_msg](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/process_msg.cpp) has an empty body and [process_cmd](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/process_cmd.cpp) is a skeleton. Recover the intended behaviour from the design, surviving code and musical examples. Explain any departures.

### Shared score for independent replay

Use one route to [Glass](../dsp-vm/examples/ensemble.rack) with no pedal, harmony or arpeggiator. The 64 frames are numbered from zero at the receiver. Simulate the second board. Keep the notes on the same input and channel for both strikes.

| Frame | Event | Expected at the instrument |
|---|---|---|
| 4 | C4 on, key 60, velocity 101 | Attack A |
| 8 | Earlier take sends CC74 at 32 | First Colour change |
| 20 | Local knob sends CC74 at 96 | Second Colour change |
| 24 | C4 off, then C4 on at velocity 101 | Release A, then attack B |
| 40 | Another board sends CC74 at 48 | Third Colour change |
| 48 | C4 off | Release B |

Expect four ordered note events and three logical Colour changes, even when six voices use the setting. Repeat with frame 24 first in the second block. Both transitions must still arrive there in order. Run each recording route above independently. The table of takes lists only CC74. Any notes routed there also belong in the take.

## Rewritten experiment prompt · draft for Jill

Complete the [MIDI processor brief](BRIEF.md) under the [lab guidance](../AGENTS.md). Use one portable C++ engine on PC and in the browser. Make every route editable and every decision inspectable. Keep the processor playable headlessly with simulated neighbours.

1. **Play Midnight Glass.** Enable harmony, play C and send C–E–G immediately. Repeat through a simulated live arpeggiator. Switch the destination for new notes while earlier notes release where they sounded. Separate surfaces interpret the P-85 escape and APC gestures. Verify a command stays out of the music and the recording when its modifier lifts first.
2. **Change the take by changing a route.** Run the shared score. Move the recording connection between one source, a combination and all three. Try recording the chord or the arpeggiator output. Show exactly what arrived at the recording port and how to play it back without accidentally applying the same transformation twice.
3. **Learn a control.** Compare replacing a matching patch default with stacking a learned assignment. Count deliveries before voice distribution. Preserve intentional fan-out and competing writers. Test an echoed panel update alongside a deliberate return route. Show where an event was consumed or a limit reached.
4. **Exercise the handoffs.** Try completing a trigger that lacks a release. Send future musical attacks to the simulated sequencer. On normal Stop, let two already triggered note echoes finish while new steps cease. DSP instruments own the sound and its decay. Keep the last applied control setting until another change arrives.

Prototype each choice an experiment can settle. Compare alternatives on the same traces under load, including disconnects, feedback and exhausted capacity. Measure latency, memory, event loss, release behaviour and the cost of tracing. Distinguish host results from Pico measurements. Recommend an option from the observed results. Bring musical preferences and product trade-offs to Jill before committing to them.

## Open for discussion

Jill is considering MIDI for most internal interactions. The scope of that idea, the representation of events, panel behaviour and the treatment of harmony changes during held notes remain open. The recording decision stands independently.
