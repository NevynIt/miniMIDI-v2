# Midnight Glass · three lab reviews

**Scope discussion with Jill · 17 December 2026** · [The performance](../ORCHESTRATION.md#midnight-glass) · [Common score](BUFFERS.md#one-block-three-writers) · [Vocabulary](GLOSSARY.md)

**Start with the same jam.** Enable harmony before playing C. Try the chord directly, then play it again with the live arp. Overdub a reply and move Colour over automation. Let another board move it again. Route the next notes to external gear. Stop the loop after a hit that triggers two echoes. Listen to what carries on.

**Review status.** MIDI processor, sequencer and DSP-VM have reviewed the scope and the seven-event score together. The next step is a design conversation in each lab. Enabling harmony mid-note and synchronizing Pulse to tempo remain open.

Each lab can simulate its neighbours. Use the short score to check event order separately from the jam. Keep the whole lab brief in view. The following prompts are drafts for Jill's review before implementation.

## MIDI processor

**Can I hear and explain every route?** [Full brief](../midi-processor/BRIEF.md)

| Sharpen the experiment | What matters |
|---|---|
| Expert check | Catch duplicate writes even when the final knob position looks right. Preserve deliberate fan-out. |
| Raw material | Original `process_msg.cpp` and `process_cmd.cpp`, MIDI bytes, USB packets, P-85 press and release times, patch CC declarations. |
| Method | Replay simulated endpoints with a virtual clock in native C++ and WASM. Use Playwright to inspect a ruleset change and a panel that echoes LED updates. Compare replacing a matching default with stacking bindings. |
| Independent evidence | Count four note events and three logical Colour changes on the single route. A command key never enters the take. The earlier musical release reaches its destination. Display updates add zero gestures. |

**Draft prompt**

> Recover the full processor and its workbench. Let a player learn a control, build instant harmony and reroute a held performance. Trace every decision. Use stand-ins for surfaces, the timed player and the instrument. Prototype choices an experiment can settle, measure delivery, latency, memory and failure behaviour, and recommend the best observed option. Bring musical preferences to Jill.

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

Jill is considering MIDI as the internal bus for most interactions. That broader choice remains open for the MIDI discussion.

The remaining questions are open for each thread's `$sharpen` and `$grill-with-docs` review.

| Thread | Ask first | Recommendation | Only then explore |
|---|---|---|---|
| MIDI | Should a panel follow the latest applied value even when automation or another board moved it? | Yes. Show the setting the instrument is using. | If yes, should it also indicate who moved it? |
| DSP-VM | Today's Pulse runs freely in Hz. If we add tempo sync, should it keep moving through the release on Stop? | Yes. Keep the last tempo while the sound decays. | If it continues, how should it rejoin the beat on restart? |

Record answers in the relevant scope and update the [glossary](GLOSSARY.md) as terms settle. Use a short decision record for consequential trade-offs Jill confirms. Leave preset packaging, cross-board control delivery, clock distribution and public interface details open. A shared scope gives each lab a starting point for discussion.
