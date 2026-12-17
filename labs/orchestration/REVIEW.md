# Midnight Glass · scope by owner

**Scope discussion with Jill · 17 December 2026** · [The performance](../ORCHESTRATION.md#midnight-glass) · [Common score](BUFFERS.md#one-block-three-writers) · [Vocabulary](GLOSSARY.md)

**Start with the same jam.** Enable harmony before playing C. Try the chord directly, then play it again with the live arp. Overdub a reply and move Colour over automation. Let another board move it again. Route the next notes to external gear. Stop the loop after a hit that triggers two echoes. Listen to what carries on.

**Agreed scope.** [Patchbay](../patchbay/BRIEF.md) owns the wiring. [DSP-VM](../dsp-vm/BRIEF.md) owns audio, [MIDI processing and mixed programs](../dsp-vm/SCOPE.md#midi-signal-processing). Use distinct scores to measure how much assembly and runtime code they can share. That implementation choice remains open.

## Interview by owner

The numbers here refer to Jill's original MIDI interview. The [decision map](#decision-map) links to the records. The Patchbay scope is agreed through Q47. The other labs keep their own review and implementation decisions.

| Questions | Who takes them | What carries forward |
|---|---|---|
| Q1 | Destination and surface | Report applied values. The surface draws them. Patchbay delivers routed updates. |
| Q2 | Lua and other callers | Choose a routed message or a direct call. Only messages reaching the recording port enter a take. |
| Q3 | Patchbay and DSP-VM | A cable connects ports. A filter is a separate node. |
| Q4–9 | DSP-VM | The input gate drives the whole authored chord. The program chooses its local outputs. Compare one stream with several buffers and start with DSP assembly. |
| Q10–14 | DSP-VM | Inspect the whole window, including an empty one. Test one regular tick and ordinary same-core shared writes before adding machinery. |
| Q15 | DSP-VM | One program may read and emit both kinds of signal. |
| Q16 | Patchbay | Connect compatible public ports across the rig. Local storage sharing remains an experiment. |
| Q17 | Authoring and runtime | Publish reusable groups. Keep private wiring private. |
| Q18 | Sequencer and destinations | Stop up to handoff. Committed repeats and releases still go out. Let sound decay. |
| Q19–20 | Surfaces and instrument authors | Tap to latch the default matrix. Audition is separate. Publish musical controls and let each surface lay them out. |
| Q21 | Compiler and loader | Install separately from activation. Try the offline browser and SD workflow. |
| Q22 | Instrument slot and Patchbay | Keep compatible routes and attached effects across a sound swap. |
| Q23–25 | Patchbay | Offer processed or original source, explicit one-tick Return and cable edits with zero generated MIDI. |
| Q26–28 | [Surfaces and assignment editor](PLAY.md#change-only-what-you-choose) | The Panic gesture, Learn and mappings stay with the surfaces. Q38 adds a rig requirement for access to Panic under load. Changing the sound alone keeps the APC map. |
| Q29 | DSP-VM | Keep audio, [MIDI](../dsp-vm/SCOPE.md#midi-signal-processing) and mixed work in one folder, brief, glossary and decision series. Patchbay tests connections with simulated processors. |
| Q30 | Patchbay | [Sum audio at unity gain](../patchbay/docs/adr/0002-separate-patching-from-processing.md#sum-audio-at-unity-gain) before the sink chain. Mixing controls and limiting are explicit choices. |
| Q31–33 | Patchbay | [One mono channel per audio cable](../patchbay/SCOPE.md#wire-the-left-and-right-sides). Stereo takes two independent connections. Splits and merges are deliberate. |
| Q34 | Patchbay | [The second cable is enough](../patchbay/SCOPE.md#add-one-cable). Share a source to split or share a sink to merge. No extra processor is required. |
| Q35 | Patchbay | Apply [one or several cable changes together](../patchbay/SCOPE.md#change-the-wiring-live) at the next local tick. |
| Q36 | Instrument slot and Patchbay | [Keep an existing cable](docs/adr/0004-install-before-activation.md) when a published output falls silent. Q39 narrows the stereo example to browser setup. |
| Q37 | Patchbay | [Switch audio immediately](../patchbay/docs/adr/0002-separate-patching-from-processing.md#change-cables-together-at-the-next-tick) at the tick boundary. A click is acceptable. Add a processor for a fade. |
| Q38 | Patchbay, runtime and surfaces | [Allow feedback](docs/adr/0003-patch-sources-to-sinks.md#leave-the-player-in-control-of-feedback). Protect the rig and keep cable edits and Panic responsive without a screen. A failed-route light is a surface idea. |
| Q39 | Patchbay and browser editor | [One audio channel per simple hardware slot](../patchbay/SCOPE.md#one-channel-on-the-hardware). Set up multichannel instruments in the [browser](PLAY.md#build-a-multichannel-instrument), drawing on Cantabile. No universal bank of spare ports. |
| Q40 | Patchbay | [Connect the cable that closes the loop](GRAPH.md#feedback-you-can-see) with a visible one-tick delay. Keep explicit Returns. |
| Q41 | Patchbay, device adapter and surface | [Apply the move](../patchbay/SCOPE.md#move-to-an-unplugged-synth). Pulse the pending destination pad until the configured synth returns. |
| Q42 | Browser editor and Patchbay | [Expose named outputs of the same instrument](PLAY.md#build-a-multichannel-instrument) on separate mono hardware slots. |
| Q43 | Patchbay | [Remove the automatic delay](GRAPH.md#feedback-you-can-see) when the loop no longer needs it. An explicit Return keeps its tick. |
| Q44 | Rig, destinations and surfaces | [Panic stays engaged until Resume](docs/adr/0002-stop-at-handoff.md#panic-stays-engaged-until-resume). Silence local outputs, request external silence and keep wiring visible and editable. |
| Q45 | Patchbay | [Clear queued music on Panic](../patchbay/SCOPE.md#recover-from-feedback), including Returns. Discard incoming music until Resume. Controls stay live. |
| Q46 | Patchbay | [Discard the contents of a removed automatic delay](../patchbay/SCOPE.md#make-the-loop-visible). Other paths carry on. |
| Q47 | Patchbay | Scope closed. Implement and measure on PC and browser. Hardware testing awaits Jill’s authorization. |

## Patchbay

**Can I change one cable and leave the rest of the jam alone?** [Revised brief](../patchbay/BRIEF.md) · [Test scores](../patchbay/SCOPE.md)

| Sharpen the experiment | What matters |
|---|---|
| Expert check | Compare the signal at every exposed port and the number of times each effect ran. A correct mix can hide duplicate work. |
| Raw material | Typed port lists, original MIDI events, PCM blocks, ordered processors, timestamps and connection edits. |
| Method | Use a virtual clock and simulated neighbours. Compare prepared routes with direct calls in native C++ and WebAssembly. Repeat with an unrelated edit. |
| Independent evidence | Six events reach the unchanged recorder in every cable test. Both outputs get reverb once. Only USB gets echo. A deliberate Return adds one tick. Time a cable cut and Panic separately during a feedback storm. |

> Patch a source through an effect to two sinks, combine sources before a sink effect and record the original feed. Change a cable mid-phrase. Close the browser. Replay a mixed feedback case through a visible Return. Prototype choices an experiment can settle. Compare event order, audio, edit time, latency, memory and missed deadlines. Recommend from the results and leave musical preferences to Jill.

## Sequencer

**Can I change the music without losing the performance?** [Full brief](../sequencer/BRIEF.md) · [All four loop modes](../sequencer/SCOPE.md)

| Sharpen the experiment | What matters |
|---|---|
| Expert check | Separate what was played, what was generated and what the destination applied. Verify that undo removes one contribution while an unrelated edit and its timing survive. |
| Raw material | Original `sequencer.cpp` and `mod_Sequencer.cpp`, timestamped notes, pedals and CCs, [Atlas events](../sequencer/fixtures/atlas-prism.csv), the seven events in the common score. |
| Method | Replay on a virtual clock with native C++ and WASM event logs. Vary service windows, split at frame 24, change tempo and move the loop boundary. Compare capture and scheduling options. |
| Independent evidence | Preserve both strikes in the short score. In the Atlas example, the overdub includes a note 576 frames late at 48 kHz. Undo removes that part. In the live rehearsal the separate bass edit survives. On Stop, emit both triggered echoes and suppress a fresh step still with the sequencer. An accepted step can sound. |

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

### MIDI Signal Processing

**Can I program a whole chord on one key and choose which outputs it plays?** [MIDI and mixed program tests](../dsp-vm/SCOPE.md#independent-experiment)

| Sharpen the experiment | What matters |
|---|---|
| Expert check | Compare inputs and emitted records separately. A generated C can hide a leaked input C. |
| Raw material | Jill's rule sketches, MIDI bytes and USB packets, DSP assembly, buffer operations and VM validation. |
| Method | Compare the unchanged VM with an independent native filter. Vary windows and capacity. Include no audio ports, no signal outputs and a mixed patch. |
| Independent evidence | C in, D–F♯–A out, then three releases. A same-time release and retrigger produce six ordered messages. Two syllables produce two bass gates. |

## First round with Jill

**Sequencer Q1.** Jill chose [one recording port](../sequencer/docs/adr/0001-record-the-routed-input.md). Patch the P-85 alone for a solo take, or merge several sources at the same port for a combined take.

## Decision map

| Owner | Recorded choices |
|---|---|
| Patchbay | [02 · Live wiring, mono cables and unity gain](../patchbay/docs/adr/0002-separate-patching-from-processing.md) |
| Sequencer | [01 · Record everything reaching one input](../sequencer/docs/adr/0001-record-the-routed-input.md) |
| DSP-VM | [22 · Whole windows and empty input](../dsp-vm/docs/adr/0022-expose-the-whole-window.md) · [23 · Share local values](../dsp-vm/docs/adr/0023-share-local-values-with-dsp.md) · [24 · Process audio and emit MIDI](../dsp-vm/docs/adr/0024-allow-a-patch-to-emit-audio-and-midi.md) |
| Shared rig | [01 · Reusable groups](docs/adr/0001-reuse-groups-as-nodes.md) · [02 · Stop at handoff](docs/adr/0002-stop-at-handoff.md) · [03 · Sources, sinks and Returns](docs/adr/0003-patch-sources-to-sinks.md) · [04 · Install, select and swap](docs/adr/0004-install-before-activation.md) · [05 · Routed MIDI or a direct call](docs/adr/0005-allow-direct-control.md) |

These are the same ten records grouped by owner. Former MIDI 01 moved to sequencer 01 and MIDI 03 to shared 05. MIDI 05, 06 and 08 moved to DSP-VM 22, 23 and 24. The harmonizer example from MIDI 04 lives in Patchbay 02. The silent keyboard from MIDI 07 lives in DSP-VM 22.

**Three distinctions to keep when integrating.**

- A surface remembers a press, a program can remember its output and an [instrument owns its voices](../dsp-vm/docs/adr/0015-instrument-voices.md). A cable retains no note history. [Run Stop and repatching separately](GRAPH.md#change-a-cable-while-a-chord-rings).
- [DSP executes all active bindings](../dsp-vm/docs/adr/0010-single-core-patch-execution.md). The [surface and its assignment editor](PLAY.md#change-only-what-you-choose) decide which requests to send. The receiving patch determines what they mean.
- The [USB build's core split](../usb-descriptors/docs/adr/0002-audio-core.md) concerns USB service and audio. The shared-value rehearsal puts two programs on one core. Crossing a core or a board needs a measured handoff. The [Lua workspace](../lua-runtime/docs/adr/0001-instrument-owns-live-configuration.md) can close while the rig keeps playing.

**To measure.** Compare a [1 ms tick](BUFFERS.md#one-processing-tick) with the existing USB block size. The sequencer supplies a scheduled arp step, DSP supplies an audio onset, and MSP changes the chord later. Patchbay preserves the ordered deliveries. Each lab can simulate the others. Preserve the result across unrelated cable edits. Compare the [two scheduling ideas](GRAPH.md#what-would-run-on-the-pico) and measure the cost of the Return. The one-tick delay is agreed. Its duration in milliseconds remains experimental.

Keep questions in the relevant review. Indicating who last moved a control is a surface choice.

| Thread | Ask first | Recommendation | Only then explore |
|---|---|---|---|
| DSP-VM | Today's Pulse runs freely in Hz. If we add tempo sync, should it keep moving through the release on Stop? | Yes. Keep the last tempo while the sound decays. | If it continues, how should it rejoin the beat on restart? |

Record answers in the relevant scope and update the [glossary](GLOSSARY.md) as terms settle. Use a short decision record for consequential trade-offs Jill confirms. Leave preset packaging, cross-board control delivery, clock distribution and public interface details open. A shared scope gives each lab a starting point for discussion.
