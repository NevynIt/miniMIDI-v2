# One performance across miniMIDI

**Shared scope for discussion with Jill · 17 December 2026** · [Events, values and audio](orchestration/BUFFERS.md) · [Three lab reviews](orchestration/REVIEW.md) · [Glossary](orchestration/GLOSSARY.md)

Sit down at the P-85. Catch the bass line you just improvised. Add drums on the next pass. Undo only the hats. Nudge one hit on the APC. Ask Lua to bring in the chorus on the next bar, then close Lua and the laptop. **The Pico keeps playing.** Reconnect the browser halfway through and see what is sounding and what is due next.

![The piano in control mode, a layered take, a step edit and a guide for playing the part back](orchestration/piano.png)

## Midnight Glass

**With harmony on, play C. Hear a chord. Play it again through the arp. Send the next notes to another synth without restarting the phrase.** The rhythm travels with the notes. Glass keeps its own tremolo and release.

```text
P-85 ──► MIDI harmony ─┬── play the chord directly ───┬──► Glass + Pulse ──► audio delay
             C E G     └── sequencer arp · C E G E ──┘
                                  └── same notes can play external gear
```

One performance preset could recall these choices. Swap any part. Edit each idea in one place.

| Lab | What the player edits | What to demonstrate independently |
|---|---|---|
| [MIDI processor](midi-processor/BRIEF.md) | Where a gesture goes and how it changes on arrival | Split, layer, turn C into C–E–G immediately, learn a control, switch destination and release the original notes. |
| [Sequencer](sequencer/SCOPE.md) | When musical events happen and which ones to remember | Run one live arp with no recorded clip or running song. Catch a phrase, overdub, undo, play automation and generate timed note echoes. |
| [DSP-VM](dsp-vm/BRIEF.md) | How an instrument sounds and how audio changes | Play the notes, share Pulse across voices, vary Colour and let an audio delay decay. Pitch tables and rhythmic modulation can shape a held sound freely. |

**What exists.** [Glass and Pulse](dsp-vm/examples/ensemble.rack) already share tremolo across six voices. [Prism](dsp-vm/examples/prism.rack) is a separate instrument. [Atlas on Prism](sequencer/fixtures/README.md) is an offline listening comparison. Midnight Glass is the proposed joint rehearsal. Its coordinated recall, routing and synchronization remain to be explored.

**What stops.** On normal Stop, end the repeating source. If a pad hit already started two note echoes, both can still sound and release. A future step in the stopped pattern stays silent. Let envelopes and audio feedback decay. Keep Panic as the explicit emergency action. Handling an unloaded instrument is a separate question.

**What can collide.** Let a recorded CC, a knob and another Pico move the same control in turn. Each change can interrupt the last. Leave the resulting value alone when the loop stops. Keep straightforward release tracking across a route change. Two musicians playing the same pitch on one external channel may interact. Preserving every voice through every collision is outside this rehearsal.

## What we want to preserve

Jill wants headless operation, overdub, spill and room for happy accidents. The three labs share the scope above for review. Their [full briefs](README.md#experiments) still apply. New interfaces and product choices remain open.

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

The router gives the P-85 surface a chance to interpret its own input **before** forwarding musical events. Jill's [original wrap chart](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/ref/Keyboards/P85%20wrap%20manual.pdf) uses the left pedal as a modifier, with the two middle octaves still playable. A different keyboard can choose another escape gesture.

Remember the decision for each press through its release. Lift the modifier first and a command still stays out of the take. Enter control mode while holding a musical note and its release still reaches the original destination. APC pad feedback stays separate from the keybed. A browser can have a different page open and show the same committed take.

### A hybrid instrument can keep several versions of a performance

![Three possible capture points for D minor seventh, from held notes to rendered audio](orchestration/capture-points.png)

Try a macro called **Distance**. Turning it fades the live synth, brings up a reversed loop and lengthens the echo. Record the gesture once. Change its bindings tomorrow and replay it, or capture the individual parameter moves to preserve the original interpretation.

For audio, try an independently playable looper. Give it a MIDI mapping for rigs that use only MIDI and a direct timed control interface for internal callers. The sequencer can cue a punch-in. The audio graph can supply the chosen input or mix. The looper owns the samples, overdub mix, fades and playback heads. A looper that retains a little less of the old recording on each pass becomes a playable effect.

## Proposed ownership

**One destination can accept many writers.** A control's destination applies updates and reports its current value. The rig's Session presents that state to clients. A DSP Studio session is a saved experiment. [Follow one control through both labs](orchestration/BUFFERS.md).

| Musical responsibility | Proposed owner | What others can rely on |
|---|---|---|
| Interpret keys, modifiers, pads and browser actions | Separate P-85, APC and web surfaces | Musical input or control requests, local gestures and display choices |
| Route, transform and release events | MIDI processor | Sources, immediate rules, recording feeds and release routing. A pulse can get a short release. A later musical attack goes to the sequencer. |
| Assign gestures to named targets | MIDI Learn and bindings | A patch can suggest a default. In the rig, a learned replacement supersedes the matching default once. Deliberate fan-out stays available. |
| Expose current state | Destination and Session | Named parameters, units, results and readback. A display refresh creates no new input unless explicitly routed. |
| Define beats and clock changes | Musical transport explored with the sequencer | Position and tempo, including when a second client follows the beat |
| Arrange and record events | Sequencer | Timed notes and controls, arpeggiation, tracks, takes, overdubs, automation and cancellation |
| Generate and process sound | DSP-VM instruments and effects | Voice allocation, envelopes, synthesis, internal modulation, parameter response and audio delay |
| Place events and move audio | Audio graph and [audio buffers](audio-buffers/BRIEF.md) | Map timestamps to frame offsets at the destination, move track windows and explore synchronization and TDM |
| Repeat recorded sound | Audio looper | Record, overdub, launch, stop, actual start position and capacity |
| Script a performance | Lua host and bindings | The same commands as other callers. Installed musical data survives interpreter exit |

The useful distinction is **who owns the result**. Transport supplies the beat. The sequencer asks for an action at a musical boundary. The receiving module confirms what actually happened. Session exposes that answer. Only the surface decides whether to flash a pad, light a key or draw a waveform.

### What should stay stable

Use small, typed C++ interfaces for musical requests, time-stamped events and state reads. Name tracks, takes and parameters independently of keys, pads or screen positions. Let callers discover capabilities and limits. Keep the public meaning of a command stable while storage, schedules and controllers evolve.

For example, “overdub drums next bar” can come from a key gesture, a script or an internal call. Distinguish queued, started, cancelled and rejected. A reconnecting surface can ask for current state. Playback must keep running if a display falls behind. Avoid feeding playback into its own recorder unless the musician explicitly selects that route.

## Which lab boundaries deserve a second look?

| Candidate | What to learn before spinning up another lab |
|---|---|
| Transport beside the sequencer | Can a second consumer follow the same clock through a tempo change, seek and restart? |
| Surface adapters beside MIDI processing | Can the same physical input play, edit and receive feedback without leaking a control or losing a release? |
| Audio looper beside audio buffers | Can a timed request land on the intended sample and survive repeated overdubs within the available memory? |
| Shared controls across Lua, MIDI and web | Can two independent clients use the same commands and recover current state without sharing UI code? |

Leave the final packaging open. We have yet to choose how much audio fits on each target or how a free loop follows a later transport change. Choose from musical demonstrations and measurements.

### A practical way to work in parallel

Use [the same short score](orchestration/BUFFERS.md#one-block-three-writers) with simulated neighbours. The [review sheet](orchestration/REVIEW.md) gives each lab its own question, raw inputs and evidence. Compare observed order and timing before settling on a common interface.

- **Sequencer and MIDI can advance together.** Agree on sources, musical timestamps, the identity of each attack and its release, and who consumes a gesture. An input device, a transformed feed and sequencer playback must remain distinguishable.
- **DSP already supplies a sound destination.** [ADR 0016](dsp-vm/docs/adr/0016-synthesis-in-patches.md) puts compiled synthesis and scripted operators in the same patch runtime. Keep the synth lab for reference sounds, operator design and comparisons.
- **Lua can start with one short command sequence.** Install a pattern, request a launch and exit. Let the native engine retain the result. The current Atlas example offers a familiar comparison for this handoff.
- **Audio can investigate capacity independently.** At 48 kHz, the 4.8-second example needs 460,800 bytes of mono 16-bit samples before an overdub or undo history. Test the buffer and storage strategy alongside event scheduling. A timed recording request and its actual start frame connect the two experiments.

Revisit the shared contracts when a second lab can replay the example. Keep the P-85, APC and browser as independent clients of those contracts. The lab containing the first demonstration need not own every module in it.

## Where these ideas came from

- Jill's [miniMIDI sequences and transformations](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md), [piano strip notes](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/hwConfig.h#L212) and [pyseq controllers and arrangements](https://github.com/NevynIt/pyseq/blob/main/pyseq/docs.md).
- [GridZero's Circuit interaction study](https://github.com/NevynIt/codezero/blob/master/specs/reference/CIRCUIT_BEHAVIOR_SPEC.md), [GridPico's surface handoff](https://github.com/NevynIt/gridpico/blob/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/USE_CASES.md#deferred-sequencing-on-two-surfaces) and the [Circuit Tracks guide](https://userguides.novationmusic.com/hc/en-gb/articles/26207128061458-Using-Circuit-Tracks-Synths-MIDI-Tracks-and-Drums).
- [Ableton routing](https://www.ableton.com/en/live-manual/12/routing-and-i-o/), [macro controls](https://www.ableton.com/en/live-manual/12/instrument-drum-and-effect-racks/) and [Softcut's recording controls](https://github.com/monome/norns/blob/main/lua/core/softcut.lua) illustrate complementary choices.
- The [firmware module boundaries](../docs/firmware-research/07-module-interface-decisions.md) and [shared contract proposals](../firmware/contracts/README.md) describe the intended integration points. The pictures here are design sketches.
