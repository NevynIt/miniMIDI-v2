# MIDI patchbay and programmable filters · Midnight Glass

**Design interview in progress.** [Latest round](#jills-fourth-round) · [Full brief](BRIEF.md) · [Vocabulary](GLOSSARY.md) · [Decisions](docs/adr/)

## Play C. Hear D major.

Play C4. Patch only the harmonizer's output to Glass. Write the program to emit D4, F♯4 and A4.

```text
           input                      output
P-85 ──► [ C4 on  ] ──► Harmony ──► [ D4 on,  F♯4 on,  A4 on  ] ──► Glass
P-85 ──► [ C4 off ] ──► Harmony ──► [ D4 off, F♯4 off, A4 off ] ──► Glass
```

Recording before the filter captures one note. Recording after it captures three. A C major version would emit its own C4, E4 and G4. Every output follows the same rules, including the C4 whose pitch happens to match the input. To hear the original key alongside D major, add a direct route or write the program to emit a fourth note.

The input gate lasts from the incoming C4 attack until its release. The program can remember which notes it has emitted across many windows. On the input release it can emit the corresponding releases through the outputs it used. The receiving instrument owns its voices and sound tails.

### Two meanings of “harmony off”

| Setup | What reaches the filter | Why a held key matters |
|---|---|---|
| Connected, running a passthrough program | C4 on arrives. The program emits a matching C4 on. | The program can remember C4. A control on another input can bring in harmony while the gate is active. |
| Filter disconnected, keyboard patched straight to Glass | Glass receives C4 directly. The disconnected input receives nothing. | The filter has no record of that attack from this path. Connecting a cable and changing a parameter are different operations. |

Test both. The behaviour of existing gates during a cable edit or program replacement remains open.

## Jill's first round

| Decision | Consequence for the lab |
|---|---|
| The panel follows the applied value. | Deliver routed updates to a simulated panel. Its surface module decides how to present them. Deciding whether to indicate the last writer belongs there. |
| Lua can send MIDI or call a module directly. | Show two ways to move Swing. Only a message arriving at the recorder enters a take. Direct calls can bypass bookkeeping and leave state inconsistent. |
| The patchbay connects ports. A filter is a node. | Wire filters with several inputs and outputs, chain them, and compare the messages before and after each one. An output is available for recording when a node actually sends events on it. |
| C gates the harmony. | When the connected harmonizer receives C's Note Off, the program releases the notes it generated. The input gate and the output pitches are separate. |

## Jill's second round

| Topic | What to carry forward |
|---|---|
| Filter authoring | Write all of Harmony in assembly. Its musical choices and gate behaviour belong to the filter program. |
| VM reuse | Test the same DSP assembler, opcodes, interpreter and program flow first. MSP names the workload. Whether it needs separate VM machinery is an experimental question. |
| Time | Collect messages over short windows, let the program inspect the window and dispatch its output. Jill is comfortable with a few milliseconds of latency. Measure the whole chain. |
| Ports | The program can choose different outputs for different messages. The patchbay connects those outputs to the rig. A single stream with local port numbers is Jill's proposed representation to test. |

### A window can contain rests, chords and retriggers

Queue only actual messages. Skip the gaps without closing held gates. A message with a zero data byte still counts. Keep the input port, timing and delivery order available, including two events at the same instant.

| Window | Input buffer | Output buffer for D major | Input → output counts |
|---|---|---|---|
| A | C4 on | Start D4, F♯4, A4 | 1 → 3 |
| B | Empty | Empty, chord still held | 0 → 0 |
| C | C4 off then C4 on at the same time | Release all three, then start all three again | 2 → 6 |
| D | C4 off | Release all three | 1 → 3 |

Move the window boundary to just before the retrigger pair. Compare the ordered results. A single final gate value would miss the second strike. Use an additional suppressing filter to exercise a nonempty input with zero outputs.

### Which instrument does the program play?

Try one ordered output buffer. Each record can carry its time, the program's local output number and its MIDI message. In a new rig, reuse the same compiled program and change only the patchbay connections.

| Local output chosen by Harmony | Rig A | Rig B |
|---|---|---|
| 1 carries D4 | Glass | External synth |
| 2 carries F♯4 and A4 | Strings | Octave filter → Glass |

The program can emit `[1 D4 on] [2 F♯4 on] [2 A4 on]` in either rig. The numbers identify outputs of this filter. MIDI channel, USB cable and hardware endpoint remain distinct. Compare a single stream against a buffer per output, checking order after the paths rejoin.

**Change the selection while playing.** Leave the cables alone. Try a second program where a control input selects one output for the next chord. Start with a chord on output 1. Replay each row from that same starting point.

| Messages in one window, in order | Expected output from this program |
|---|---|
| Select 2 → C4 off → C4 on | Release the chord on 1, start it on 2 |
| C4 off → C4 on → select 2 | Release the chord on 1, start it on 1. The next attack will use 2. |

The program remembers where it played. The patchbay simply delivers its messages.

## Jill's third round

**Q10 · [The whole window is available](docs/adr/0005-expose-the-whole-window.md).** The program can read the last message before deciding what to emit first. Grouping can be musically significant.

**Q11 · [Local values can be shared with DSP](docs/adr/0006-share-local-values-with-dsp.md).** A MIDI filter and a DSP patch on the same device may deliberately use a shared buffer. A write creates no implicit MIDI message.

### Play three keys. Shape one note.

For this rehearsal, write a filter that emits the highest new attack in each window and remembers which releases to send. It also counts every held input key. Try a version of Glass that gets brighter as the count rises.

```text
                  ┌── G on / off ──┬──► Glass
C E G ──► filter ─┤                └──► recording port
                  └── held count ─────► Glass brightness
```

| Played in successive windows | Filter's note output | Shared count | What to listen for |
|---|---|---:|---|
| Press C4, E4, G4 together | G4 on | 3 | One bright G |
| Release C4 | — | 2 | G darkens |
| Release E4 | — | 1 | G darkens again |
| Release G4 | G4 off | 0 | The release tail |

The take contains two messages. Repeat with the filter also emitting the four count changes to the recording port. Expect six messages. Keep Glass reading the shared value in both runs. The current [Glass example](../dsp-vm/examples/ensemble.rack) uses a shared tremolo signal and a Colour parameter. The held count is a proposed addition for the rehearsal.

**Move one boundary.** Give the same program the same timed attacks in two groups, `[C E] [G]`. It should emit E then G. The single group `[C E G]` should produce only G. Repeat both groupings with passthrough. Both runs must deliver all three attacks and their releases in order.

For independent replay, keep window boundaries, input order, starting state and observed shared reads alongside the workbench trace. Compare a simulated DSP reader with the expected score. Measure the first read that sees each write and the first audible change separately. The MIDI take keeps its usual meaning.

## Jill's fourth round

| Question | Direction for the Pico |
|---|---|
| Q12 · Choosing a window | Custom durations are appealing but may be too costly. Start with one regular interval for the experiment. A program can remember attacks across windows. Leave independent schedules per patch open. |
| Q13 · The first instant of G | Use [ordinary execution order](docs/adr/0006-share-local-values-with-dsp.md). Show the author which core runs each part and in what order. When MSP writes the held count and DSP reads next on that core, the value is already there. Skip any special wait for the attack. |
| Q14 · Silent keyboard | [Explicitly supported in scope](docs/adr/0007-allow-output-without-midi-input.md). A program can read Pulse and emit a CC while its MIDI input count is zero. Silence at the input can produce either silence or music at the output. |

For the first test, let MSP read the last value of Pulse, then let DSP advance Pulse. On the next pass MSP sees the updated value. With no keys pressed, compare a passthrough filter against a program that sends only changes in the controller value. Trace the reads, MIDI output and actual deliveries. This test can use a simulated Pulse.

### Play the bass with your voice

**Jill's idea for discussion.** Give an author the option of writing one patch that reads audio, MIDI and shared values together and emits both audio and MIDI. Here is a proposed rehearsal.

```text
Mic · “da … DA”  ─┐                 ┌─► voice with tremolo
Keys · hold C4   ─┼─► one patch ────┼─► C2 on/off for each syllable
Shared Pulse     ─┘                 └─► CC74 follows vocal level
```

Press C4 in an earlier window. Sing twice with a gap, then release the key. Use the same envelope follower to shape the voice, trigger the bass and move CC74. Pulse supplies tremolo. Expect two C2 attacks, two releases and a higher controller peak on the louder syllable. No new key messages arrive during either syllable. Try a short burst whose attack and release both occur within one block. The final level alone would hide the hit.

| What could be shared | Smallest experiment |
|---|---|
| One assembly program | Read the key selection, follow the audio level once and use that result for both outputs. A patch can append messages as crossings occur and let the host dispatch them after processing. |
| One patchbay | Describe the connections once. Try binding audio streams to compatible inputs, delivering ordered MIDI records to MIDI inputs and exposing the local shared cells used by the patch. Let the program perform the conversion from sound to notes. |
| One runtime | Compare that program with separate MSP and DSP programs on the same core, using the same inputs and expected performance. Also measure a MIDI-only program and an audio-only program to find the cost of unused capabilities. |

**Existing evidence.** [Sidechain](../dsp-vm/examples/sidechain.dsp) follows a signal's level. [Prism](../dsp-vm/examples/prism.rack#L28-L95) combines block, sample and postblock work in one part. The [rack](../dsp-vm/include/dsp/rack.hpp#L51-L95) receives events privately. The [USB engine](../usb-descriptors/src/engine.hpp#L6-L22) accepts MIDI and returns audio. The proposed patch needs program access to incoming records and a way to return generated ones. Keep [routing outside the audio instruction loop](../dsp-vm/docs/adr/0006-direct-register-operands.md) in the first comparison.

**Pico check.** Try the USB example's existing 64 frames at 48 kHz as one interval, about 1.33 ms. Use prerecorded or generated syllables for repeatable comparison. Count RAM, copies, peak event capacity, longest block, missed audio deadlines and actual MIDI delivery delay. Exercise a full output buffer during a release. Report board timings only when measured. The example interval is a starting point for the experiment.

## What goes into a take

The recorder listens to one port. Every event arriving there goes into the take in order. Change the routing while keeping the instrument's input the same.

| Route to the recording port | CC74 reaching Glass | CC74 in the take |
|---|---|---|
| Local knob | 32 → 96 → 48 | 96 |
| Earlier take and local knob | 32 → 96 → 48 | 32 → 96 |
| Earlier take, local knob and second Pico | 32 → 96 → 48 | 32 → 96 → 48 |

These are incoming controller values. Glass maps them into its Colour range. Observing the last setting cannot reconstruct the performance. An audio recording captures the resulting sound.

## Can one VM process both audio and MIDI?

**First candidate for the experiment.** Let the host collect messages, present bounded buffers, run the existing DSP program flow and dispatch the records the program wrote. Keep the program responsible for the musical work. Start with an ordinary block program that reads a count, walks event records and writes its own output count. The input and output buffers may have different capacities. Each also has a separate count of valid records for this window.

```text
           collect a short window         run one filter           deliver
inputs ──► [ordered input records] ──► DSP-VM program ──► [ordered output records] ──► patchbay
                                          ↕
                                    persistent state
```

| What the current DSP code provides | What to verify for MIDI |
|---|---|
| [Block and sample execution](../dsp-vm/src/vm.cpp#L248-L289) with [integer operations, branches and indexed access](../dsp-vm/src/vm.cpp#L451-L564) | Try a loop inside the block entry point. Also test running the sample step over populated records only. Both candidates must make the whole input window available before the first output. |
| [Declared buffers with individual sizes](../dsp-vm/src/program.cpp#L347-L364) and [persistent state](../dsp-vm/src/vm.cpp#L78-L108) | Use separate read and write positions. Check input count, output capacity, output count and retained gate state across empty windows. |
| [Audio reads and writes](../dsp-vm/src/vm.cpp#L565-L573) both use the current frame. [SIZE](../dsp-vm/src/vm.cpp#L666-L671) reports frames. | Establish how a program can write three records for a single input using general buffers. A frame count alone cannot describe this result. |
| [Program validation](../dsp-vm/src/program.cpp#L181-L189) requires an output channel. [Preparation](../dsp-vm/src/vm.cpp#L225-L239) requires a positive frame count and [execution cost](../dsp-vm/src/vm.cpp#L290-L297) is bounded using that count. | Keep the event count independent of the frame count. Verify output from Pulse with zero input messages. Measure idle cost, audio layout overhead and the effect of the frame budget on bursts. |
| [Buffer cells depend on the numeric profile](../dsp-vm/include/dsp/numeric.hpp#L12-L23). [Stores check finite values](../dsp-vm/src/vm.cpp#L554-L562) and the [audio path scales and clips samples](../dsp-vm/src/vm.cpp#L702-L717). | Verify exact round trips for message bytes, ports, counts and times. Include high bits and zeroes. Charge any packing and copying to the candidate being measured. |
| The [rack receives a separate list of timed events](../dsp-vm/src/rack.cpp#L185-L201) and [applies them in order](../dsp-vm/src/rack.cpp#L274-L289). | That list feeds the instrument host. The filter experiment must expose records to the program and consume its emitted records. Today's rack already playing MIDI proves only the instrument side. |

Try the unchanged instruction set first. If a concrete limitation appears, compare the smallest change that addresses it against that baseline. Record the exact input that exposed the problem. Keep the [existing audio program model](../dsp-vm/docs/adr/0006-direct-register-operands.md) intact. A common VM can run independent programs on different schedules.

**Measure the cost of a chain.** Pass one collected window through successive filters in the same service cycle. Check for additional waits at each hop. Measure end-to-end delay, jitter and ordering through several stages, including a direct path that rejoins a processed one. Exercise explicit feedback separately.

## What would make this convincing?

| Check | Evidence to gather |
|---|---|
| Follow a gesture to each destination | Count actual deliveries, including repeats. One duplicate assignment can leave the final setting looking correct. Two deliberate layers must both play. |
| Start from the original material | Read Jill’s rule definitions, input handling and data types. Keep original MIDI bytes, USB packets, source, cable, channel, press and release times, route edits and patch defaults alongside the expected performance. |
| Reproduce a live fault | Replay the same events with a virtual clock in native C++ and WebAssembly. Split processing at a retrigger. Use Playwright to change a rule while a note is held and simulate a panel that echoes its LED updates. |
| Check against an independent score | Compare each destination with the expected events for that program and grouping before comparing the two builds. Count missing, extra and reordered events, unintended feedback and releases delivered to the wrong destination. |

## What survives from the first design?

Jill sketched a language of rules and compact records. The same [design notes](https://github.com/NevynIt/miniMIDI/blob/d8b836085acdf8d169fd01c2e44308ce8b9cfe49/src/miniMIDI.md) appear in the earlier snapshot and in [src v0](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md). Use these ideas to test what authors can express in the shared assembly. Binary compatibility with the sketch remains outside the decisions made so far.

| Earlier evidence | Question for the experiment |
|---|---|
| [Human-readable rules compiled on a PC](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md#L27-L36) and [record layouts](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/data_types.h#L22-L49) | A rule has three 16-bit fields. A match has two. A transformation has four bytes. How compact is the equivalent behaviour in DSP assembly? |
| [Every matching rule fires](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md#L77-L107). Matches can inspect event fields and status variables scoped by port, cable, channel, message and key. | Can two inputs share harmony state while the filter remembers each playing key separately? What happens when one rule updates a variable another reads? |
| [Transformations](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md#L108-L118) describe a target and operator, options and two parameter bytes. Operators include arithmetic, curves, table lookups and register access. A port can itself be a target. | Try expressing port selection through a filter's own outputs. Test the same program in two different rigs. Preserve the ability to chain transformations and inspect their intermediate values. |
| [Active notes](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/data_types.h#L56-L71) were listed per sequencer slot with port, cable, channel and pitch. The [notes on looping](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md#L46-L52) describe releasing sent notes at Stop. | Apply that insight to a filter with a held input. Distinguish the old sequencer bookkeeping from Jill's new requirement to add harmony during a gate. |
| [Return paths](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md#L5-L15) allow creative loops and anticipate deadlock. | Exercise a return path that terminates musically, then a runaway loop. Check the fate of an unrelated note release. |

[USB input](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/midi.cpp#L8-L12) handed packets to [an empty message handler](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/process_msg.cpp). [Command handling](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/process_cmd.cpp) and [sequence execution](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/sequencer.cpp) were unfinished. The later [package and assembly sketch](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/todo.md#L45-L79) suggests authoring tools. The sources reviewed leave the complete MIDI grammar, encoding details and runtime semantics to develop.

## Shared score for independent replay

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

The frame numbers define the [shared receiver test](../orchestration/BUFFERS.md#one-block-three-writers). For a live windowed path, log the original event time, when processing completed and when delivery occurred. A receiver cannot play a past frame. Distinguish the intentionally buffered timeline from measured lateness. Test that changing the window split preserves order and that the rig never silently merges the release and retrigger.

## Rewritten experiment prompt · draft for Jill

Complete the [MIDI processor brief](BRIEF.md) under the [lab guidance](../AGENTS.md). Develop a simple patchbay and programmable MIDI filters in portable C++ for PC and the browser. Start by running MIDI programs on the DSP-VM. Reuse its assembler, instruction set, program flow, validation and debugging tools wherever the evidence supports it. Keep the processor playable headlessly with simulated neighbours.

1. **Author the entire harmonizer.** Run the D major score above. Trace one input into three independent outputs and their releases. Inspect input and output records, program state, port selection and actual delivery across windows. Try passthrough, suppression and a second filter. Verify exact delivery with a full output buffer and make overload visible.
2. **Play Midnight Glass.** Use the C major version with a simulated live arp. Repatch new notes to another instrument and follow every earlier release. Compare a filter parameter change, a cable edit and replacement of a running program. Let separate surfaces interpret P-85 escape and APC gestures. Verify that a command stays out of the music and recording when its modifier lifts first.
3. **Change the take by changing a route.** Run the seven-event score. Move the recording connection between one source, a combination and all three. Try recording the chord or the arpeggiator output. Show exactly what arrived at the recording port and how to play it back without accidentally applying the same transformation twice.
4. **Learn a control.** Compare replacing a matching patch default with stacking a learned assignment. Count deliveries before voice distribution. Preserve intentional fan-out and competing writers. Test an echoed panel update alongside a deliberate return route. Compare sending MIDI from a simulated Lua caller with making a direct call to Swing.
5. **Exercise the handoffs.** Explore the original scheduling hooks with a trigger that needs a release and a simulated sequencer. On normal Stop, let two already triggered note echoes finish while new steps cease. DSP instruments own the sound and its decay. Keep the last applied control setting until another change arrives.
6. **Play three keys to shape one note.** Use the [whole-window example](#jills-third-round). Change the grouping and compare the emitted notes. Trace the shared count into a simulated instrument. Verify the two takes with and without explicit count messages. Then let a simulated Pulse drive CCs through empty input windows. Show execution order and measure idle work.

Prototype each choice an experiment can settle. Compare alternatives on the same traces under load, including disconnects, feedback, exhausted capacity and a fault during chord generation. Track generated messages separately from dispatched messages. Measure latency, memory, event loss, release behaviour and the cost of tracing. Distinguish host results from Pico measurements. Recommend an option from the observed results. Bring musical preferences and product trade-offs to Jill before committing to them.

## Open for discussion

| Musical choice for Jill | Rehearsal |
|---|---|
| Should one author be able to write the entire voice and bass example in a single program? | Calculate the vocal envelope once and use it to shape audio, gate notes and move CC74. |
| How far should a common patchbay go? | Patch the mic, keys, audio return and bass synth together, with Pulse visible as a shared value. Move the bass to a second synth while the voice stays put. |

Keep the musical behaviour of individual programs separate from the behaviour of the rig when a cable or instrument disappears. Measure VM reuse, window duration, port representation and processing order before recommending an implementation.
