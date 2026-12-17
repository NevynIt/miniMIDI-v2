# Midnight Glass · three lab reviews

**Scope discussion with Jill · 17 December 2026** · [The performance](../ORCHESTRATION.md#midnight-glass) · [Common score](BUFFERS.md#one-block-three-writers) · [Vocabulary](GLOSSARY.md)

**Start with the same jam.** Enable harmony before playing C. Try the chord directly, then play it again with the live arp. Overdub a reply and move Colour over automation. Let another board move it again. Route the next notes to external gear. Stop the loop after a hit that triggers two echoes. Listen to what carries on.

**Review status.** MIDI processor, sequencer and DSP-VM have reviewed the shared rehearsal and the seven-event score together. Jill's MIDI rounds have since clarified [connections](../midi-processor/SCOPE.md#jills-first-round), [filter programs](../midi-processor/SCOPE.md#jills-second-round) and [window access and local sharing](../midi-processor/SCOPE.md#jills-third-round). Synchronizing Pulse to tempo remains open.

Each lab can simulate its neighbours. Use the short score to check event order separately from the jam. Keep the whole lab brief in view. The following prompts are drafts for Jill's review before implementation.

## MIDI processor

**Can I program a whole chord, play it from one key and choose where each note goes?** [Full brief](../midi-processor/BRIEF.md) · [MIDI Signal Processing (MSP)](../midi-processor/SCOPE.md)

| Sharpen the experiment | What matters |
|---|---|
| Expert check | Compare the input, the program's emitted records and actual deliveries. A generated C can hide a leaked input C. A correct final knob position can hide a duplicate write. |
| Raw material | DSP assembly, execution phases and buffer operations, Jill's original rules and transformations, MIDI bytes, USB packets, P-85 key times, patch CC declarations. |
| Method | Try existing DSP programs' block and sample execution models with sparse MIDI buffers. Replay a chain on a virtual clock in native C++ and WASM. Vary window boundaries and output capacity. Inspect Learn and panel feedback with Playwright. |
| Independent evidence | C in, D–F♯–A out, then three releases. A same-time release and retrigger produce six ordered messages. Separately, count four note events and three Colour changes in the shared score. Commands and display refreshes add zero musical events. |

**Draft prompt**

> Recover the full processor and workbench. Author a harmonizer in assembly, starting with the DSP-VM unchanged. Use a whole input window to select a note and share the count of held keys with an instrument. Connect filters, switch outputs from the program, record either side, learn a control and trace every delivery. Simulate surfaces, sequencer and instruments. Prototype each choice an experiment can settle. Measure event order, fidelity, chain latency, memory and failure behaviour. Recommend from the results and bring musical preferences to Jill.

## Sequencer

**Can I change the music without losing the performance?** [Full brief](../sequencer/BRIEF.md) · [All four loop modes](../sequencer/SCOPE.md)

| Sharpen the experiment | What matters |
|---|---|
| Expert check | Separate what was played, what was generated and what the destination applied. Verify that undo removes one contribution while an unrelated edit and its timing survive. |
| Raw material | Original `sequencer.cpp` and `mod_Sequencer.cpp`, timestamped notes, pedals and CCs, [Atlas events](../sequencer/fixtures/atlas-prism.csv), the seven events in the common score. |
| Method | Replay on a virtual clock with native C++ and WASM event logs. Vary service windows, split at frame 24, change tempo and move the loop boundary. Compare capture and scheduling options. |
| Independent evidence | Preserve both strikes in the short score. In the Atlas example, the overdub includes a note 576 frames late at 48 kHz. Undo removes that part. In the live rehearsal the separate bass edit survives. On Stop, two triggered echoes finish and the next pattern step stays silent. |

**Draft prompt**

> Explore the full headless sequencer through the same C++ operations from two independent callers. Run the live arp without a song. Recover a phrase, overdub, edit and undo. Switch destinations and close a controller during playback. Prototype choices an experiment can settle. Compare event order, lateness, queue peaks, memory and audible results. Recommend the best observed option. Bring musical preferences to Jill.

## DSP-VM

**When does a change become audible?** [Full brief](../dsp-vm/BRIEF.md) · [Existing decisions](../dsp-vm/docs/adr/)

| Sharpen the experiment | What matters |
|---|---|
| Expert check | Distinguish event arrival, parameter write, first patch read and audible response. |
| Raw material | [Original buffer diagrams and workbook](../dsp-vm/docs/original-buffers.md), [Glass and Pulse](../dsp-vm/examples/ensemble.rack), event records, registers, shared cells and PCM samples. |
| Method | Replay simulated neighbours through native C++ and WASM. Inspect Studio traces, vary block boundaries, permute writer order and compare equal-configuration renders. Measure Pico timing separately. |
| Independent evidence | Trace the release and retrigger in order, all three control writes and Pulse reads. Keep rendering past the 64 frames to hear the tail. Locate the first affected sample against a reference render. Account for block-rate differences. |

**Draft prompt**

> Use the existing instrument runtime to explore Midnight Glass. Supply timed notes and competing Colour moves. Trace modulation and the sound left after a route change. Prototype choices an experiment can settle around parameter delivery, storage and timing. Measure correctness, audible consequences, memory and execution cost. Recommend the best observed option. Bring musical preferences to Jill.

## First round with Jill

**Sequencer Q1 · decided by Jill.** The recorder selects one input port and records every event arriving there in order. Routing determines the contents. Route just the P-85 for a solo take, or merge several sources into that same port for a combined take. The recorder needs no separate gesture versus all-writers mode.

**MIDI Q1–Q4 · answered by Jill.** The panel module displays the applied value. MIDI delivers the routed update. A caller can use MIDI or bypass it with a direct call. The patchbay connects ports. Programmable filters can have several inputs and outputs and can be chained. The harmonizer uses the incoming C as a gate for all its generated notes.

## Second MIDI round with Jill

**Q5–Q9 · clarified by Jill.** The program emits every output, including any C that sounds like its input. A connected filter running passthrough can remember a held C. An input disconnected at the time of the attack missed it. The program can choose among its outputs. The patchbay connects them to the rig.

**To test.** Run the same DSP assembly, opcodes and execution flow over [short windows of MIDI messages](BUFFERS.md#midi-processing-windows). Compare one ordered stream carrying local output numbers with separate buffers. Leave VM changes, the encoding and behaviour during live rewiring open.

## Third MIDI round with Jill

**Q10–Q11 · agreed.** A program may inspect the entire input window before emitting anything. A MIDI filter and DSP patch on one device may deliberately share a value. In [one note shaped by three keys](BUFFERS.md#one-note-shaped-by-three-keys), the held-key count affects the sound directly. Recording the count as MIDI requires sending messages to the recording port.

The [MIDI scope](../midi-processor/SCOPE.md#open-for-discussion) tracks the next questions about programmable filters. Indicating who last moved a control is a surface choice.

| Thread | Ask first | Recommendation | Only then explore |
|---|---|---|---|
| DSP-VM | Today's Pulse runs freely in Hz. If we add tempo sync, should it keep moving through the release on Stop? | Yes. Keep the last tempo while the sound decays. | If it continues, how should it rejoin the beat on restart? |

Record answers in the relevant scope and update the [glossary](GLOSSARY.md) as terms settle. Use a short decision record for consequential trade-offs Jill confirms. Leave preset packaging, cross-board control delivery, clock distribution and public interface details open. A shared scope gives each lab a starting point for discussion.
