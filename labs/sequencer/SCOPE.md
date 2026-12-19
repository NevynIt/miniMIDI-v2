# Sequencer scope · Play, overdub, undo

**Jill's transport decision · 19 December 2026.** A jump skips the intervening score. Execute cues at the destination once and continue from there. Keep the actual sound, controls and wiring until changed. Never reconstruct skipped program selections, fades, releases or routes. A skipped release can leave a note sounding. Panic remains explicit. See [R03 and R04](../orchestration/rounds/PLAN.md).

[**Play the implemented experiment**](README.md) · [API, checks and limits](docs/interface.md)

**Scope review · 17 December 2026** · [Full brief](BRIEF.md) · [Midnight Glass](../ORCHESTRATION.md#midnight-glass) · [Lab review](../orchestration/REVIEW.md#sequencer)

**Keep the music playable without a screen.** The headless C++ sequencer will record, generate and arrange timed musical events on the Pico. The first playtest should let you catch a riff, overdub a reply, move a bass hit and undo the reply from a different controller. The bass edit and the original feel should survive.

**[Decisions and experiment brief](INTERVIEW.md)** · The Patchbay connects ports. DSP-VM programs can transform MIDI and make sound. The sequencer keeps musical time, takes and pending events. See [round one](INTERVIEW.md#round-1--jills-answers), [round two](INTERVIEW.md#round-2--jills-answers) and [arranging](INTERVIEW.md#round-3--arranging).

**Familiar by default.** Compare the same gesture on [sequencers and drum machines](docs/hardware-notes.md). [Listen to two Capture choices](fixtures/catch-the-hats.mp3), see Jill's decisions on [Capture, scenes and chains](INTERVIEW.md#round-4--familiar-controls) and [playing against the clock](INTERVIEW.md#round-5--playing-against-the-clock), then review [what happens when the clock returns](INTERVIEW.md#round-6--when-the-clock-comes-back).

[Listen to the 19-second example](fixtures/atlas-prism.mp3) · [Inspect the score and results](fixtures/README.md)

![The original Atlas sound, the same notes on Prism, an extra part and a return to the original notes](fixtures/atlas-prism.png)

The original listening example uses a prepared score. The [live sequencer experiment](README.md) now includes an editable take and a separate Lua and Prism replay.

## The first performance

1. **Play without pressing Record.** With the clock running, press Capture on an empty track. Recover the last two completed bars and hear them loop from the next bar. See the notes, their original timing and any pedal movements. Repeat with a free first take. It loops immediately at the played duration while you choose the beat count.
2. **Overdub a reply.** Each track plays one pattern at a time. Add a reply over three passes without leaving overdub. Hear each pass under the next. Come in a little late on purpose. Move one upcoming bass hit and hear the edit this pass. The late attack stays late. Undo the whole reply in one action while the edited bass keeps running.
3. **Hand it over.** Queue a variation from a second controller. Close the first one. When it returns, it sees the current beat, pending change, active notes and take history. The queue survives the departure of the caller.
4. **Let it spill.** Play over the loop. Stop just after a hit that triggers two note echoes. Hear both finish. Inspect the releases when live notes and playback overlap. Leave external voice collisions audible and avoid resetting another player's controls.
5. **Keep the glitch.** Deliberately leave a note without a release in the event editor. [The loop repeats the attack](docs/adr/0002-replay-the-events-as-recorded.md) without inventing a release at the wrap.

## What belongs here

| The musician wants to… | Sequencer responsibility | Partner |
|---|---|---|
| Arpeggiate a held chord | Generate timed notes live, even before recording or starting a song. Keep playing when the destination changes. | A [DSP-VM MIDI program](../dsp-vm/SCOPE.md#midi-signal-processing) can build a chord immediately. The [Patchbay](../patchbay/BRIEF.md) routes the result. DSP-VM or external gear sounds the notes. |
| Capture a performance | Select one recording port and keep every arriving event in order, with timing and overdub membership. See [Q1](../orchestration/REVIEW.md#first-round-with-jill). | Patchbay connections determine the sources at the [recording port](docs/adr/0001-record-the-routed-input.md). An audio recorder preserves rendered sound. |
| Move a control while the clip plays | Record or emit ordered changes. Also expose settings such as Swing to other callers. | The destination reports its latest applied value. The [shared rehearsal](../orchestration/BUFFERS.md#one-block-three-writers) distinguishes events from that value. |
| Stop one part | Cancel [fresh steps still with the sequencer](../orchestration/docs/adr/0002-stop-at-handoff.md). Emit releases and triggered echoes through the current wiring. | DSP-VM handles voice and audio tails. Panic is a separate explicit action. |

One clock advances the engine independently of how many cables are connected. Expose [recording and command inputs, playback and automation outputs and timed processors](../orchestration/GRAPH.md#one-sequencer-several-moments-in-time). A recording cable pulled after an attack can leave an incomplete take. How to play that take belongs to the sequencer review.

The same performance should run against a virtual clock on a PC, in the browser through WebAssembly, and with no screen or synth attached. A local sound preview makes timing audible. An optional adapter plays the same score on Prism.

## What should come out of the lab?

| Reusable piece | Experiment that proves its value |
|---|---|
| Musical time and transport | Feed the same clock to the sequencer and a metronome. Switch tempo, seek and inject a delayed clock update. Compare scheduled and actual times. |
| Event recording and pattern editing | Open one performance as a live take, a step grid and a timeline. Keep original event times and overdub membership through edits and save/reload. |
| A small C++ interface | Drive the same requests from a native caller and a web controller. Add Lua and MIDI adapters without adding gesture or display concepts to the core. |
| Repeatable performances | Save inputs, edits, clock changes, random seed and expected outputs. Replay the same case in the Patchbay, a renderer or a debugger. |
| A timing and memory budget | Measure late events, peak queue use, event storage, undo depth and worst service time for realistic music and bursts. Report hardware evidence separately. |

### Agree on behavior before fixing the interface

Use “overdub this track at the next bar” as the first example. These are responsibilities to test, with C++ names and storage still open.

| Direction | Information to exchange |
|---|---|
| Caller to owner | A request ID, a stable target, a musical operation and when it should take effect. Distinguish immediate, next boundary and explicit position. |
| Clock and inputs to engine | Time window, run identity, selected source and timestamped notes, pedals and controls. Preserve event origin through transformations. |
| Engine to destinations | Ordered events with time and source, enough information to pair ordinary releases, and cancellation of future work for one part. The destination maps time to audio frames. |
| Owner to callers | Queued, applied, cancelled or rejected, with effective time and reason where relevant. A fresh snapshot exposes active state and available limits. |

Keep the timing path bounded. The engine can run with scripting, rendering and detailed tracing switched off. Make a full queue visible and protect releases. A slow display can skip old frames.

### Capture from one controller and launch from another

[Capture and Launch](INTERVIEW.md#q9--capture-and-launch) are separate operations in the headless C++ API. A script can capture silently, exit and leave the phrase for a player to launch later.

| Default performance gesture | What the player hears |
|---|---|
| Capture on an empty track | The last two completed bars start playing at the next bar. |
| Capture while A plays | Keep A's length. With a one-bar A, mute either recorded pass or undo both together. Every scene sharing A hears the change. |
| Explicitly capture into empty B | B takes over next bar with just the recorded events. A is still available. |

For the API rehearsal, have the caller name the destination explicitly. Select a different slot on the APC while a script captures into A. Check that the script still reaches A and the other controller can discover and undo the layer. The Patchbay determines what arrives at the recording port throughout.

### Change the groove without losing the beat

| Gesture | Bar 1 | Bar 2 | Bar 3 | Bar 4 |
|---|---|---|---|---|
| Tap B during a two-bar A | A starts | B starts | B repeats | B repeats |
| Play A then B as a chain | A starts | A finishes | B plays | A starts again |

B lasts one bar. A scene also starts on the next shared bar. Mark a seven-beat bass track Continue and it keeps its position while the drums change. Controllers can report both the playing pattern and the pending choice.

### Play with the drummer

With the transport stopped, the first chord sounds its first arp note immediately. During playback the arp joins on the next subdivision.

**This is one.** A player can mark a new shared bar immediately from any capable controller. Bring in fresh drums on that beat. Let the seven-beat bass continue and a free loop drift. The sequencer owns the cue and each surface chooses how to send it.

If the external clock disappears, keep playing at the last steady tempo and report the loss. [When it returns](INTERVIEW.md#round-6--when-the-clock-comes-back), ease back to its tempo without jumping or replaying missed beats. Keep the overdub and queued changes intact. A stopped transport stays stopped.

One simulated interruption covers the lab. Defer extra cable-failure handling until a real performance exposes a problem.

### Mute one pass from another controller

The [pass decision](docs/adr/0003-keep-overdub-passes-addressable.md) gives us a practical test for the public C++ interface. One uninterrupted overdub contains kick, hats and clap, each recorded on a separate pass. Close the controller used to record it.

| What the second caller needs | Proposed engine behaviour |
|---|---|
| Discover what was recorded | List the pattern's overdubs and their recorded passes, with stable references, recording order and current mute state. |
| Silence just the hats | Set mute on the chosen pass explicitly. A second request for the same state leaves it muted. The other passes continue. |
| Pick up the result elsewhere | Report when the change applies. A newly connected client can read the current state without any history from the first controller. |
| Restore or undo | Unmuting restores the hats at their original timing. Undoing the overdub removes all three passes together and leaves unrelated edits intact. |

Try this with a headless caller, then have another client discover the result and unmute the hats. Lua, a browser or an APC adapter can choose their own controls. A pad position and the current revolution of the loop are both poor identifiers for a recorded pass.

## Keep the full experiment in view

| Explore | What to listen for or inspect |
|---|---|
| All [four loop modes](../ORCHESTRATION.md#four-equally-valid-ways-to-loop) | Fixed grid, first take sets the pulse, shared beat with unequal lengths, and deliberate drift. At a shared tempo, three and four beats meet after twelve. Independent periods keep their own phase. |
| Recording and transformation | Select the played chord or its generated notes. Recover a phrase crossing the history boundary. Track held keys, sustain and note ends across a loop seam. Check that playback does not silently record itself. |
| Performance and expression | Multiple slots and tracks, chords, step and live entry, velocity, gates, ties, swing, microtiming, chance, repeated hits, direction, rate, pattern chains and queued scenes. Try a repeatable variation every third pass. |
| Timed control | Record a macro, automate individual parameters, draw a looping envelope and preview the next notes for a guide strip. Cue a separate audio looper and compare the requested and acknowledged positions. |
| Investigation | Run, pause, step, seek and restart. Inspect pending, emitted, cancelled and late events. Save, reopen and replay the whole scenario. Compare native and WASM traces through stalls, clock loss and resource limits. |

## Work that can overlap

| Lab | Independent work after scope review | First meeting point |
|---|---|---|
| Patchbay, sequencer and DSP-VM | Supply simulated neighbours for the same [performance](../ORCHESTRATION.md#midnight-glass). Surfaces interpret gestures. Patchbay connects ports. The sequencer arranges events. DSP-VM programs transform notes and render sound. | Compare note order and control changes. Switch sounds while arpeggiating. |
| Lua | Install a pattern, request a launch and exit. | Replay the [reference phrase](fixtures/atlas-prism.csv) with the script closed. |
| Audio buffers and looper | Explore track timing and ring wrap independently of the looper's sample storage, fades and overdubs. | Compare a next-bar request with the first recorded frame, including a rejected request when full. |
| Surfaces | Compare provisional interfaces once two callers can drive the same commands. | Reconnect during playback and recover current and pending state. |

For the first run, supply local input traces, an event log, a small audible output and a simulated audio destination. Keep the Patchbay, physical surfaces, Lua runtime, instrument implementation and sample storage independently replaceable. Exercise real neighbors as they become available.

### Two behaviours to verify

- **Free first take.** Check that the first repeat starts as soon as the player closes the loop. Confirming the beat count later should leave the captured performance intact. Introducing a shared clock leaves its period alone. An explicit Sync restarts the phrase on beat one of the next shared bar at the shared tempo, even if this cuts the old lap short. Honour releases and echoes already owed.
- **Live step edit.** On beat two, move a pending kick from four to three. Hear it on three this pass. Repeat the experiment moving four to one. The gap lasts until one on the next pass. Trace edits made either side of handoff separately. Also enter a standalone attack or release and check that playback preserves it.

The first performance is a way to test the boundaries early. Completion still includes the [full experiment](BRIEF.md#full-experiment), native and WASM behavior, the interactive workbench and an honest account of Pico costs and remaining limits.
