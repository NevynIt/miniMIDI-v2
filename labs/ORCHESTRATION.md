# One performance across miniMIDI

[Shared requirements and build alignment](../docs/one-minimidi.md) · [Experiment queue and handoffs](orchestration/rounds/README.md) · [Ordered briefs](orchestration/rounds/PLAN.md) · [Sampled instruments](orchestration/rounds/SAMPLER.md)

**Shared scope for discussion with Jill · 17 December 2026** · [Play, Patch and Build](orchestration/PLAY.md) · [One graph for the rig](orchestration/GRAPH.md) · [Events, values and audio](orchestration/BUFFERS.md) · [Decision map](orchestration/REVIEW.md#decision-map) · [Glossary](orchestration/GLOSSARY.md)

Sit down at the P-85. Catch the bass line you just improvised. Add drums on the next pass. Undo only the hats. Nudge one hit on the APC. Ask Lua to bring in the chorus on the next bar, then close Lua and the laptop. **The Pico keeps playing.** Reconnect the browser halfway through and see what is sounding and what is due next.

![The piano in control mode, a layered take, a step edit and a guide for playing the part back](orchestration/piano.png)

**[Patchbay](patchbay/BRIEF.md) connects MIDI and audio ports.** [DSP-VM](dsp-vm/BRIEF.md) owns instruments, audio effects, [MIDI Signal Processing](dsp-vm/SCOPE.md#midi-signal-processing) and mixed programs. The [interview by owner](orchestration/REVIEW.md#interview-by-owner) records the split. [Changing a sound leaves the controller alone](orchestration/PLAY.md#change-only-what-you-choose) unless the player deliberately recalls both.

## One tap to start

On the default APC matrix a tap connects a source to a sink and stays latched. Load Twin pluck into Synth 2. On the MIDI page it receives notes. On the audio page, patch its mono output through reverb to a monitor and USB 1. Add echo to USB 1 alone. [Stereo takes two mono cables](patchbay/SCOPE.md#wire-the-left-and-right-sides). The player chooses each split and merge. A running sequence, a drone and another board can supply more sources. [Follow this performance from the first cable to authoring an instrument](orchestration/PLAY.md#grow-one-performance).

The simple hardware audio matrix uses one mono channel per slot. Prepare [multichannel instruments in the browser](orchestration/PLAY.md#build-a-multichannel-instrument) and keep playing after disconnect. [Feedback is allowed](orchestration/GRAPH.md#feedback-you-can-see). Keep the rig protected and make sure the player can still cut a cable or reach Panic with no computer.

The labs propose testing [one 1 ms processing tick](orchestration/BUFFERS.md#one-processing-tick) and [prepared operations on Pico](orchestration/GRAPH.md#what-would-run-on-the-pico). Current hardware evidence covers parts of this path. The whole performance is a design goal.

## Midnight Glass

**With harmony on, play C. Hear a chord. Play it again through the arp. Send the next notes to another synth without restarting the phrase.** The rhythm travels with the notes. Glass keeps its own tremolo and release.

```text
P-85 ── C ──► Harmony ── C E G ──► Glass + Pulse ──► audio delay
                            └────► sequencer arp ── C E G E ──► Glass or external gear
```

Harmony receives one C and emits all three notes. Even the C at its output comes from the program. Try [a second version](dsp-vm/SCOPE.md#play-c-hear-d-major) that plays D, F♯ and A from the same key. Connect the processed source to record the chord. Choose **Before Harmony** to record only C.

**Turn the idea around.** [Play three keys and hear one note](orchestration/BUFFERS.md#one-note-shaped-by-three-keys). A filter sees all three attacks in one window and sends only the highest. A local DSP patch reads the shared key count so the held note darkens as the other fingers lift.

**Let sound play the next instrument.** A program can follow Pulse and send MIDI while the keyboard is idle. Try [one patch that handles audio and MIDI together](orchestration/BUFFERS.md#could-one-patch-do-both). Hold a key to select a bass pitch and sing the rhythm into a mic.

One performance preset could recall these choices. Swap any part. Edit each idea in one place.

| Responsibility | What the player edits | What to demonstrate independently |
|---|---|---|
| [Patchbay](patchbay/BRIEF.md) | Connections on the MIDI and audio pages | Hear the chord while recording the original key. Send the synth through reverb to a monitor and USB 1, with echo only on USB 1. |
| [MIDI Signal Processing](dsp-vm/SCOPE.md#midi-signal-processing) | What a program does with its inputs and which outputs it uses | Turn C into three independently emitted notes. Release them when C lifts. Repeat with no incoming notes and Pulse driving a CC. |
| [Sequencer](sequencer/SCOPE.md) | When musical events happen and which ones to remember | Run one live arp with no recorded clip or running song. Catch a phrase, overdub, undo, play automation and generate timed note echoes. |
| [DSP-VM](dsp-vm/BRIEF.md) | How an instrument sounds and how audio changes | Play the notes, share Pulse across voices, vary Colour and let an audio delay decay. Pitch tables and rhythmic modulation can shape a held sound freely. |

**What exists.** [Glass and Pulse](dsp-vm/examples/ensemble.rack) already share tremolo across six voices. [Prism](dsp-vm/examples/prism.rack) is a separate instrument. [Atlas on Prism](sequencer/fixtures/README.md) is an offline listening comparison. Midnight Glass is the proposed joint rehearsal. Its coordinated recall, routing and synchronization remain to be explored. The [MIDI scores in DSP-VM](dsp-vm/SCOPE.md#midi-signal-processing) will [test the same DSP assembly, instructions and execution flow](orchestration/BUFFERS.md#midi-processing-windows) on ordered messages.

**Stop a part.** Cancel fresh steps still in the sequencer. An event [already accepted by its destination](orchestration/docs/adr/0002-stop-at-handoff.md) can still sound. The sequencer still emits the two echoes triggered by an earlier hit and their releases. Let envelopes and audio feedback decay.

**[Panic stays engaged until Resume](orchestration/docs/adr/0002-stop-at-handoff.md#panic-stays-engaged-until-resume).** Silence local outputs and request silence from external instruments. The Patchbay clears waiting music and discards incoming music. Controls and wiring stay available. The musician can fix the connection and resume with fresh signals.

**Pull a cable.** The [patchbay](patchbay/docs/adr/0002-separate-patching-from-processing.md) sends nothing on the edit. Every subsequent message, including a release or echo, travels through the current wiring. A synth can miss a release and keep sounding. [Compare three runs of the same score](orchestration/GRAPH.md#change-a-cable-while-a-chord-rings).

**What can collide.** Let a recorded CC, a knob and another Pico move the same control in turn. Each change can interrupt the last. Leave the resulting value alone when the loop stops. Trace releases as the player changes destinations. Switching between connected outputs and unplugging an active route are separate cases to explore. Two musicians playing the same pitch on one external channel may interact. Preserving every voice through every collision is outside this rehearsal.

## What we want to preserve

Jill wants headless operation, overdub, spill and room for happy accidents. The [revised briefs](README.md#experiments) separate Patchbay, sequencer and DSP-VM work. New interfaces and product choices remain open.

- **A headless instrument.** Native C++ owns the live music. Internal callers, MIDI controllers, Lua and the browser can all control it. A surface can arrive or disappear during a take.
- **Record and overdub as you play.** Edit the resulting pattern on a grid without losing the timing, velocity, duration or pedal movement of untouched notes. Keep a rolling memory so a missed Record press need not cost the last few bars.
- **Choose what to remember.** The sequencer recorder listens to [one recording port](orchestration/REVIEW.md#first-round-with-jill). Route the chord, the arp output or any mix of sources there. Every event arriving at that port goes into the take. An audio recorder preserves the sound.
- **Perform the arrangement.** Queue and chain patterns and scenes. Give tracks different lengths, rates and directions. Mix a seven-beat bass line with four-beat drums. Change the melody every third pass. Record a control curve or a macro as freely as a note.
- **Use the instrument to learn its own parts.** Silence the melody while the accompaniment keeps going. Let the piano lights preview the missing notes. Distinguish the keys under your fingers from what the instruments are sounding.

### Four equally valid ways to loop

| How you start | What keeps time |
|---|---|
| Choose a tempo and a length, then record | The existing grid |
| Play freely and close the first loop | The take establishes the pulse with a chosen or confirmed beat count |
| Loop parts of different lengths together | One shared beat, independent wrap points |
| Let loops gradually move apart | Independent periods, with no automatic realignment |

### The piano can be a control surface while you play

![A P-85 key can play a voice or start recording. The owner confirms the result to all connected surfaces.](orchestration/p85-paths.png)

The P-85 surface interprets each gesture **before** sending musical events to the rig. Jill's [original wrap chart](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/ref/Keyboards/P85%20wrap%20manual.pdf) uses the left pedal as a modifier, with the two middle octaves still playable. A different keyboard can choose another escape gesture.

The surface remembers the role of each press through its release. Lift the modifier first and a command still stays out of the take. Enter control mode while holding a musical note and the surface still sends its release. Current connections determine who receives it. APC pad feedback stays separate from the keybed. A browser can have a different page open and show the same committed take.

### A hybrid instrument can keep several versions of a performance

![Three possible capture points for D minor seventh, from held notes to rendered audio](orchestration/capture-points.png)

Try a macro called **Distance**. Turning it fades the live synth, brings up a reversed loop and lengthens the echo. Record the gesture once. Change its bindings tomorrow and replay it, or capture the individual parameter moves to preserve the original interpretation.

For audio, try an independently playable looper. Give it a MIDI mapping for rigs that use only MIDI and a direct timed control interface for internal callers. The sequencer can cue a punch-in. The audio graph can supply the chosen input or mix. The looper owns the samples, overdub mix, fades and playback heads. A looper that retains a little less of the old recording on each pass becomes a playable effect.

## Proposed ownership

**One destination can accept many writers.** A control's destination applies updates and reports its current value. The rig's Session presents that state to clients. A DSP Studio session is a saved experiment. [Follow one control across the rig](orchestration/BUFFERS.md).

**Read a node by its [public ports](orchestration/GRAPH.md#read-the-ports).** A MIDI input and audio output make a synth. Reverse those types and a detector can play a second synth. A single compatible input and output of the same kind can form an insert. These roles work with native routines and VM programs. Jill agreed that one patch can perform both audio and MIDI work and that [a group can become a reusable node](orchestration/docs/adr/0001-reuse-groups-as-nodes.md). The [playing surfaces](orchestration/PLAY.md) can present a simple matrix even when the instrument contains many parts.

| Musical responsibility | Proposed owner | What others can rely on |
|---|---|---|
| Interpret keys, modifiers, pads and browser actions | Separate P-85, APC and web surfaces | Musical input or control requests, local gestures and display choices |
| Connect MIDI and audio | [Patchbay](patchbay/BRIEF.md) | Offer compatible sources and sinks, enable or disable routes, order effects at both ends and create explicit delayed Returns. |
| Generate, consume or transform MIDI | [DSP-VM](dsp-vm/SCOPE.md#midi-signal-processing) | Use ordered messages, state and shared values. A program can choose local outputs or perform an action with no signal output. |
| Configure controls | [Surface and assignment editor](orchestration/PLAY.md#change-only-what-you-choose) | The APC keeps its CCs on a sound change. A destination interprets them. Selecting both setups with one Program Change is an explicit choice. |
| Prepare complex wiring | [Browser editor and compiler](orchestration/PLAY.md#bring-the-workshop-with-the-instrument) | Publish the ports of a group. Keep installation, activation and surface selection independent. |
| Expose current state | Destination and Session | Named parameters, units, results and readback. The Patchbay delivers routed updates. The surface displays the applied value. An ordinary display refresh creates no new performance gesture. |
| Define beats and clock changes | Musical transport explored with the sequencer | Position and tempo, including when a second client follows the beat |
| Arrange and record events | [Sequencer](sequencer/SCOPE.md) | One engine can offer recording and command sinks, playback and automation sources, a live arp and timed note effects. Its clock runs independently of the cables. |
| Generate and process sound | [DSP-VM](dsp-vm/BRIEF.md) | Voice allocation, envelopes, synthesis, internal modulation, parameter response and audio delay |
| Place events and move audio | Audio graph and [audio buffers](audio-buffers/BRIEF.md) | Map timestamps to frame offsets at the destination, move track windows and carry audio and messages over physical TDM |
| Repeat recorded sound | Audio looper | Record, overdub, launch, stop, actual start position and capacity |
| Script a performance | Lua host and bindings | Send routed MIDI or [call a module directly](orchestration/docs/adr/0005-allow-direct-control.md). Direct calls can bypass recording and feedback. Installed musical data survives interpreter exit. |

The useful distinction is **who owns the result**. Transport supplies the beat. The sequencer asks for an action at a musical boundary. The receiving module confirms what actually happened. Session exposes that answer. Only the surface decides whether to flash a pad, light a key or draw a waveform.

[Stack Boot](stack-boot/BRIEF.md) assigns physical resources and commissions peers before the graph can use them. [Object Store](object-store/BRIEF.md) persists files and publishes read-only views for USB. [Probe Hub](probe-hub/BRIEF.md) verifies physical targets and collects diagnostics. See [active assignments](README.md#experiments) for the full roster.

### What should stay stable

Use small, typed C++ interfaces for musical requests, time-stamped events and state reads. Name tracks, takes and parameters independently of keys, pads or screen positions. Let callers discover capabilities and limits. Keep the public meaning of a command stable while storage, schedules and controllers evolve.

For example, “overdub drums next bar” can come from a key gesture, a script or an internal call. Distinguish queued, started, cancelled and rejected. A reconnecting surface can ask for current state. Playback must keep running if a display falls behind. Avoid feeding playback into its own recorder unless the musician explicitly selects that route.

## Which lab boundaries deserve a second look?

| Candidate | What to learn before spinning up another lab |
|---|---|
| Transport beside the sequencer | Can a second consumer follow the same clock through a tempo change, seek and restart? |
| MSP and DSP on one runtime | What does the common assembler and VM cost for an event-only program, a sink with zero outputs and a mixed instrument? |
| Independent surface adapters | Can the same physical input play, edit and receive feedback without leaking a control or losing a release? |
| Audio looper beside audio buffers | Can a timed request land on the intended sample and survive repeated overdubs within the available memory? |
| Shared controls across Lua, MIDI and web | Can two independent clients use the same commands and recover current state without sharing UI code? |

Leave the final packaging open. We have yet to choose how much audio fits on each target or how a free loop follows a later transport change. Choose from musical demonstrations and measurements.

### A practical way to work in parallel

Use [the same short score](orchestration/BUFFERS.md#one-block-three-writers) with simulated neighbours. The [review sheet](orchestration/REVIEW.md) gives each lab its own question, raw inputs and evidence. Compare observed order and timing before settling on a common interface.

- **Patchbay and sequencer can advance together.** Test the delivery log and the recorded take separately. A producer can remember a note it owes. A route keeps no note history. The surface interprets the press.
- **DSP-VM compares MIDI and audio using one assembly.** Start with a native reference, a simple event program and [Vocal Bass](dsp-vm/SCOPE.md#play-the-bass-with-your-voice). Only the author chooses how sound becomes a note or a note becomes sound.
- **DSP already supplies a sound destination.** [ADR 0016](dsp-vm/docs/adr/0016-synthesis-in-patches.md) puts compiled synthesis and scripted operators in the same patch runtime. Keep the synth lab for reference sounds, operator design and comparisons.
- **Lua can start with one short command sequence.** Install a pattern, request a launch and exit. Let the native engine retain the result. The current Atlas example offers a familiar comparison for this handoff.
- **Audio can investigate capacity independently.** At 48 kHz, the 4.8-second example needs 460,800 bytes of mono 16-bit samples before an overdub or undo history. Test the buffer and storage strategy alongside event scheduling. A timed recording request and its actual start frame connect the two experiments.

Revisit the shared contracts when a second lab can replay the example. Keep the P-85, APC and browser as independent clients of those contracts. The lab containing the first demonstration need not own every module in it.

## Where these ideas came from

- Jill's [miniMIDI sequences and transformations](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md), [piano strip notes](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/hwConfig.h#L212) and [pyseq controllers and arrangements](https://github.com/NevynIt/pyseq/blob/main/pyseq/docs.md).
- [GridZero's Circuit interaction study](https://github.com/NevynIt/codezero/blob/master/specs/reference/CIRCUIT_BEHAVIOR_SPEC.md), [GridPico's surface handoff](https://github.com/NevynIt/gridpico/blob/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/USE_CASES.md#deferred-sequencing-on-two-surfaces) and the [Circuit Tracks guide](https://userguides.novationmusic.com/hc/en-gb/articles/26207128061458-Using-Circuit-Tracks-Synths-MIDI-Tracks-and-Drums).
- [Ableton routing](https://www.ableton.com/en/live-manual/12/routing-and-i-o/), [macro controls](https://www.ableton.com/en/live-manual/12/instrument-drum-and-effect-racks/) and [Softcut's recording controls](https://github.com/monome/norns/blob/main/lua/core/softcut.lua) illustrate complementary choices.
- The [firmware module boundaries](../docs/firmware-research/07-module-interface-decisions.md) and [shared contract proposals](../firmware/contracts/README.md) describe the intended integration points. The pictures here are design sketches.
