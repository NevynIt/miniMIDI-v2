# Patchbay · One move at a time

**Scope agreed with Jill · 17 December 2026** · [Brief](BRIEF.md) · [Public port roles](../orchestration/GRAPH.md#read-the-ports) · [Interview by owner](../orchestration/REVIEW.md#interview-by-owner)

## Two pages, one instrument

```text
MIDI     P-85 → Harmony ┬→ Synth 2
                        └→ Recorder
Audio    Synth 2 → Reverb ┬→ Monitor
                          └→ USB 1 → Echo → Computer
                   Mic ───────┘
```

| Change just this | Expected result |
|---|---|
| Play C | The Harmony fixture supplies D, F♯ and A on one MIDI output. The synth and recorder receive the same three attacks. Harmony runs once. |
| Connect **Before Harmony** to the recorder instead | Only C reaches the recorder. The synth still receives the chord. The original source is available on request. |
| Connect the microphone to USB 1 | Reverb runs once on the synth's mono output. The monitor receives that sound. Echo runs once on the combined USB 1 signal. Only USB 1 receives the mic. |
| Replace Twin pluck with Glass in Synth 2 | Keep compatible routes, the slot reverb and the USB echo. The instrument's own effects travel with it. An unchanged APC still sends the same CCs. |
| Add a running player | Treat its output like any other source. Connecting a second listener creates no second performance. |
| Send to another board | A local MIDI sink feeds an adapter. Simulate the remote source independently. Returning sound needs its own route. |

A processor can emit one chord on one port or choose several local outputs. The Patchbay connects the [ports the author exposes](../orchestration/GRAPH.md#read-the-ports). This example uses a synth with one MIDI input and one mono audio output. A command input can change something without producing another signal.

### Wire the left and right sides

**Q31–33.** [Each audio cable is mono](docs/adr/0002-separate-patching-from-processing.md#one-audio-cable-carries-one-channel). In the browser, try a stereo synth that plays a low click on L and a high click on R. Use two empty monitor inputs with no effects.

| Wiring | Left monitor | Right monitor |
|---|---|---|
| L → left only | Low | Silence |
| Add R → right | Low | High |
| Pull L → left | Silence | High |
| Cross the two cables | High | Low |
| Deliberately split L to both monitors, leave R out | Low | Low |
| Deliberately merge L and R into left only | Low + high | Silence |

Use different clicks so that copying one side to both monitors is easy to spot. Repeat with USB channels 1 and 2. Check that editing either route leaves the other alone.

### Add one cable

**Q34.** Start each run with L → left monitor. Change one matrix cell, then turn it off again. Use only the synth and the two monitors.

| Second cable | Left monitor | Right monitor |
|---|---|---|
| L → right monitor | Low | Low |
| R → left monitor | Low + high | Silence |

Removing the second cable must restore the original result in both runs. Check that the synth ran once per tick and the processor list stayed unchanged.

### Hear the room in both places, the echo only on USB

**Q30.** [Sum audio at unity gain](docs/adr/0002-separate-patching-from-processing.md#sum-audio-at-unity-gain). The musician can add a mixer or limiter to the chain.

Test the wiring with four mono samples. Synth 2 makes a click of ¼ at frame 0. Its simulated room adds one reflection at half level one frame later. USB adds one repeat of its entire mix at half level two frames later.

| What reaches each sink | Frame 0 | Frame 1 | Frame 2 | Frame 3 |
|---|---:|---:|---:|---:|
| Monitor on every run | ¼ | ⅛ | 0 | 0 |
| USB with Synth 2 alone | ¼ | ⅛ | ⅛ | ¹⁄₁₆ |
| USB with a silent mic added | ¼ | ⅛ | ⅛ | ¹⁄₁₆ |
| USB with a mic click of ⅛ at frame 1 | ¼ | ¼ | ⅛ | ⅛ |

Start each run with empty effect memory. Check that the room runs once before the split and Echo runs once after the mix. Repeat across a block boundary between frames 1 and 2. The repeat must survive. For listening, stretch the delays so the two reflections are easy to hear.

**Check headroom offline.** Send two simultaneous samples of ¾ to a fresh sink with a half-gain insert. The reference sum is 1½ and the insert returns ¾. A result of ½ reveals clipping before the insert. Measure the range and cost of each numeric format separately from any final device conversion.

## Change a cable

**Q25.** Enable or disable a connection like plugging or pulling a cable. The edit emits nothing. No route holds a note, pairs releases, schedules echoes, interprets CCs or recalls a control map.

Use the [three runs](../orchestration/GRAPH.md#change-a-cable-while-a-chord-rings) of one score. Feed one attack, its release and two repeats with their releases. A parallel recorder left connected receives all six events in this score. Disconnect Glass after the attack and it gets just one. Connect Brass in its place before the release and Brass gets the remaining five. The missed release may leave Glass sounding. Reconnect and verify zero replay.

Compare an input left connected to a [passthrough program](../dsp-vm/SCOPE.md#two-meanings-of-harmony-off) with one disconnected during a press. Repeat with sustain and a physical port retiring. Keep device lifetime separate from cable edits. [Normal Stop](../orchestration/docs/adr/0002-stop-at-handoff.md) concerns what the sequencer still sends.

### Change the wiring live

In the browser, prepare a group with two named mono outputs, L and R, connected to USB 1 and 2 respectively. These published ports belong to this particular group. Use constant test samples of +¼ and −½ offline. Inspect the dry signals before any effects.

| Move | What to check |
|---|---|
| Q35 · Swap both cables in one request | For the rest of the current tick USB reads (+¼, −½). From the first sample of the next tick it reads (−½, +¼). No intermediate wiring appears. |
| Q36 · Keep both group ports, select a mono sound, then restore stereo | While the mono sound feeds L, R supplies zero. Both cables remain. Restoring stereo brings back R without a wiring edit. |
| Q37 · Pull only the first cable | At the next tick USB 1 steps from +¼ to zero in one sample. USB 2 stays at −½. A click is acceptable. A fade requires an explicit processor. |

Repeat with an echo attached to USB 2. Observe the input to the echo separately from its tail. Check the [edit boundary](docs/adr/0002-separate-patching-from-processing.md#change-cables-together-at-the-next-tick) independently of the proposed tick duration.

### One channel on the hardware

**Q39.** Play the first score from a simple mono Synth 2 slot. There is no spare Output 2 to prepare. In the [browser rehearsal](../orchestration/PLAY.md#build-a-multichannel-instrument), use one kit with separate kick, snare and room outputs. Change one room cable, close the editor and verify all four destinations. Compare the actual deliveries with the wiring the musician left behind. A port that exists and is silent differs from a port the instrument never offered.

**Q42.** Publish Kick on slot 1 and Snare on slot 2 from that same kit. Use a single test instrument with four distinguishable outputs. With the browser closed, reroute only Snare. Check the kick and both room signals against the unchanged take. Count one kit instance and one performance of each hit.

### Move to an unplugged synth

**Q41.** Keep a parallel recorder connected throughout. Make the move from Glass to a [configured external synth](../orchestration/docs/adr/0003-patch-sources-to-sinks.md#a-configured-destination-can-be-pending) in one edit. Use complete presses and releases.

| What the player does | What reaches the instruments | Recorder so far |
|---|---|---|
| Play C before the move | Glass gets C | C |
| Move with the external synth absent, then play D | Glass is disconnected. The external route is pending and its pad pulses. Neither instrument gets D. | C, D |
| Connect a different device and play E | The route stays pending. Neither device gets E. | C, D, E |
| Reconnect the configured synth and play F | It gets F alone. The pending pulse ends. | C, D, E, F |

Repeat with the pending route switched off before reconnecting. It must stay off. Check how reliably the adapter can identify the intended device separately from the musical result.

## Feed a recording port

The [sequencer recorder](../sequencer/docs/adr/0001-record-the-routed-input.md) listens to one port. Use a simple event log in its place here. Change the routing while keeping the instrument's input the same.

| Route to the recording port | CC74 reaching Glass | CC74 at the recording port |
|---|---|---|
| Local knob | 32 → 96 → 48 | 96 |
| Earlier take and local knob | 32 → 96 → 48 | 32 → 96 |
| Earlier take, local knob and second Pico | 32 → 96 → 48 | 32 → 96 → 48 |

These are incoming controller values. Glass maps them into its Colour range. Observing the last setting cannot reconstruct the performance. An audio recording captures the resulting sound.

Replay the [seven events](../orchestration/BUFFERS.md#one-block-three-writers) with a simulated second board. Retain the release before the retrigger at frame 24 even when a window starts there. Count deliveries at each input. A final CC value of 48 alone could hide a lost change.

## Make the loop visible

**Q38.** Keep playing through feedback. A loop alone is no reason to reject the musician's move. The player can cut the cable or invoke Panic with the browser closed, including under overload. A connection that genuinely fails should be identifiable without reading a message. The [surface](../orchestration/PLAY.md#put-it-back-in-the-musicians-hands) owns the indication and the gesture.

| Rehearsal | Independent check |
|---|---|
| Q40 · Feed Synth 2 into a detector and send its notes back to Synth 2 | The forward audio arrives in tick N. The [closing MIDI cable](../orchestration/GRAPH.md#feedback-you-can-see) is visibly delayed and delivers its first response in tick N + 1. Repeat with an explicit Return and check for the same single tick of delay. |
| Q43 · Replace the synth feed with a mic and leave the detector's MIDI cable in place | Send a fresh detector event in tick M after the edit. The automatic path delivers in M and loses its delay indication. A path through an explicit Return delivers in M + 1. |
| Double the returning events on every pass while a second keyboard is playing | In simulation, saturate the event buffers. Try cutting the route, then repeat with Panic. Count ticks until each takes effect, lost releases on the unrelated path, queue peaks and missed audio deadlines. Check whether the loop restarts on its own. |
| Feed a growing audio signal back into itself | Use an offline capture. Measure peaks and time to quiet. Check physical output protection with the hardware owner separately. A responsive editor alone cannot establish that the outputs are safe. |
| Compare a feedback connection with a [pending external route](#move-to-an-unplugged-synth) | The loop is active and delayed. The pending route carries nothing. Each can be disconnected without touching the other. |

**Q46 · Catch the last event.** In two separate runs, put C into the delayed path in tick M−1. Open the loop at the start of M by replacing the synth feed with the mic. Send a fresh G through the same detector cable in M. Observe the receiver with no other input.

| Path | Tick M | Tick M+1 |
|---|---|---|
| Automatic delay removed by the edit | G only | Silence |
| Explicit Return left in place | C | G |

Use the same comparison with two distinct audio impulses. Check that removing an automatic delay leaves an unrelated Return untouched.

### Recover from feedback

**Q44.** [Panic stays engaged until Resume](../orchestration/docs/adr/0002-stop-at-handoff.md#panic-stays-engaged-until-resume). Run the following score with simulated destinations and no browser. Compare it with ordinary Stop, which allows spill.

| Action | Check |
|---|---|
| Invoke Panic while the loop is busy | Time the request, local silence and the external silence request separately. Simulate an external instrument that ignores it. Local recovery must still work. |
| Release the control and let ticks pass | Musical output stays suspended. Controls and route readback remain responsive. |
| Replace the synth feed with the mic and reconnect a pending destination | The new wiring is visible, the automatic delay disappears and the destination becomes available. Output stays suspended. |
| Explicitly Resume, then send a new note | The new note follows the edited wiring. The original loop stays disconnected. |

**Q45 · Resume with fresh music.** Run this score with an automatic delay, then with an explicit Return. Leave the path connected so that only Panic can clear it.

| Before Panic | During Panic | After explicit Resume | What reaches the receiver |
|---|---|---|---|
| C is waiting for the next tick | Play D, E, F | Play G | G only, after the path's usual delay |

Repeat with audio impulses and a routed musical CC. Check that the first output after Resume contains no old samples or controller moves. While Panic is engaged, verify that an unrelated wiring edit, its display update and Resume all get through. Record what the Patchbay delivers separately from any sound or events the receiving engines create themselves.

## Independent experiment

**Agreed implementation prompt.** Build the [Patchbay](BRIEF.md) using simulated neighbours and an injectable clock. Start with timestamped messages, channel and cable identity, sample blocks, declared ports and a list of edits. Use identical input for native and browser runs.

1. Repeat the two-page score with two ordered effects at each end. Use distinguishable effects so swapping them is audible or visible. Compare every sink with an independently calculated event list or audio mix. Count processor invocations as well as messages. Split, rejoin and remove a path.
2. Run the cable, recorder and feedback scores. Include a rejected connection, an autonomous source, link interruption, an unrelated live edit and bursts at the exact moment of an edit. Test a prepared composite with the editor absent. Expose port types and unresolved connections.
3. Compare [direct calls and prepared routing plans](../orchestration/GRAPH.md#what-would-run-on-the-pico) with the same processors. Test a [1 ms local tick](../orchestration/BUFFERS.md#one-processing-tick) against the 64-frame reference. Preserve order and offsets on forward paths. Measure collection, completion and delivery separately.

Prototype each choice an experiment can settle. Record wrong or missing deliveries, sample differences, worst edit time, latency, missed deadlines, copies, peak RAM and idle cost. Distinguish host results from measurements on each Pico. Recommend from those results. Bring decisions about what a musician should hear to Jill.
