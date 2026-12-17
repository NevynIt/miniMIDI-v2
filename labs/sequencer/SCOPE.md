# Sequencer proposal · Play, overdub, undo

**For discussion · 17 December 2026** · [Full brief](BRIEF.md) · [Midnight Glass](../ORCHESTRATION.md#midnight-glass) · [Lab review](../orchestration/REVIEW.md#sequencer)

**Keep the music playable without a screen.** The proposed headless C++ sequencer records, generates and arranges timed musical events on the Pico. The question is whether you can change the performer, controller, sound or clock while keeping the take and its feel. Settle the scope with Jill before implementation.

[Listen to the 19-second example](fixtures/atlas-prism.mp3) · [Inspect the score and results](fixtures/README.md)

![The original Atlas sound, the same notes on Prism, an extra part and a return to the original notes](fixtures/atlas-prism.png)

This listening example uses existing Lua and DSP builds with an offline score. The live operations below are proposed work.

## The first performance

1. **Play without pressing Record.** Recover the last two bars from a bounded history. See the notes, their original timing and any pedal movements. Repeat with a free first take and choose how many beats it spans.
2. **Overdub a reply.** Come in a little late on purpose. Switch to the step editor and move one other note. The late attack stays late. Undo just the reply while the bass keeps running.
3. **Hand it over.** Queue a variation from a second controller. Close the first one. When it returns, it sees the current beat, pending change, active notes and take history. The queue survives the departure of the caller.
4. **Let it spill.** Play over the loop. Stop just after a hit that triggers two note echoes. Hear both finish. Inspect the releases when live notes and playback overlap. Leave external voice collisions audible and avoid resetting another player's controls.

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

### Two decisions worth learning from

- **A first loop tells us its duration. How should the player establish the beat count?** Compare a preset meter and bar count with a suggested tempo that the player can halve or double. Preserve the performance while they choose.
- **When does an edit become audible?** Compare immediate edits with next-beat or next-loop changes while holding notes. Watch for doubled attacks, missing releases and differences between what a surface shows and what actually played.

The first performance is a way to test the boundaries early. Completion still includes the [full experiment](BRIEF.md#full-experiment), native and WASM behavior, the interactive workbench and an honest account of Pico costs and remaining limits.
