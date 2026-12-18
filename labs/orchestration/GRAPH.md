# One graph for a playable rig

**Design discussion** · [Play, Patch and Build](PLAY.md) · [Midnight Glass](../ORCHESTRATION.md#midnight-glass) · [Patchbay](../patchbay/SCOPE.md) · [Sequencer](../sequencer/SCOPE.md) · [DSP-VM](../dsp-vm/SCOPE.md)

**The player connects ports. The author connects the parts inside an instrument.** Jill wants a [simple public patchbay](docs/adr/0003-patch-sources-to-sinks.md) even when a group has many internal connections. The graph below is what the author might open in Build.

**Hold C4. Sing “da … DA”. Unplug the mic. The bass keeps playing.** Move one cable and the same take plays an external synth. Close the editor and leave the Pico running.

```mermaid
flowchart LR
    mic[Mic] -->|Audio| voice[Voice to bass · VM]
    key[P-85] -->|Held C4| voice
    pulse[(Pulse)] -->|Shared value| voice
    voice -->|Tremolo voice| monitor[Audio out]
    voice -->|C2 notes + CC74| seq[Sequencer · native]
    clock[Transport] -->|Musical time| seq
    voice -->|Live| glass[Glass]
    seq -->|Playback| glass
    glass -->|Bass| monitor
```

In this rehearsal, the voice and bass use separate audio channels. A single envelope drives the vocal effect, both bass attacks and the movement of CC74. Record the generated MIDI, then play it directly into Glass. The live input and the take can also play together. Recording playback requires an explicit route.

**[Save the wiring as an instrument](docs/adr/0001-reuse-groups-as-nodes.md).** Select Pulse and the voice patch, expose a threshold knob, then save the group as **Vocal Bass**. Drop it into a second rig. This time a recorded drum track supplies the rhythm and a sequencer supplies the pitch. The group still has the same audio and MIDI ports.

## Read the ports

**One program can play different roles.** Count the public signal ports and read their types. A chord can travel on one MIDI port. [Each audio cable carries one channel](../patchbay/docs/adr/0002-separate-patching-from-processing.md#one-audio-cable-carries-one-channel). A stereo synth exposes L and R as two independent mono outputs. Parameter knobs, shared cells and internal calls do not add cables to the simple matrix.

| Public signal inputs → outputs | What a player can use | Example |
|---|---|---|
| None → one or more | A source on the matching page for each published output | MIDI generator, drone |
| One or more → none | A sink for each published input | An event recorder or a command that calls an API |
| One → one of the same kind | An effect in a compatible chain | MIDI harmony, audio reverb |
| MIDI → audio | A MIDI sink and one audio source per output channel | Synth 2 |
| Audio → MIDI | An audio sink and a MIDI source | Gate detector |
| Several interacting inputs or outputs | Set up the relationships in the web editor. Expose useful ports or a simpler group for playing. | Vocal Bass with a mic, key input, shared Pulse, audio and notes |

The simple hardware audio matrix exposes one channel per slot. The [browser sets up multichannel groups](PLAY.md#build-a-multichannel-instrument) and can expose different outputs of one instance on separate slots. The prepared rig plays on the hardware after disconnect. Editing a public route leaves the private connections alone.

**An insert needs matching ports.** A simple audio insert has one mono input and one mono output. A processor can work on stereo internally and publish two inputs and two outputs. A MIDI-to-audio program appears on two pages. The conversion lives inside the node. A cable never converts a note to sound. A node without any signal ports has no matrix connection.

**Silence leaves the port list alone.** A MIDI effect can receive no messages this tick and still emit notes. A sink can do useful work without emitting a signal. A [program](../dsp-vm/SCOPE.md#midi-signal-processing) or a native routine can play any of these roles.

## What goes on the canvas?

| What the player sees | What the rig needs |
|---|---|
| A programmable patch | One author can work in assembly with audio, ordered MIDI records and shared values together. The program can emit notes and controls even with zero incoming messages. |
| A compiled node | A native C++ mixer, transport, sequencer or other routine can expose ports directly. Keep each engine independently callable. |
| A reusable group | Connect a few nodes, expose selected ports and controls, give the group a name, then use it like a single instrument. Opening a group reveals its wiring. A compatible native implementation could replace the group without moving its cables. |
| A buffer or hardware endpoint | A named buffer can appear as a patch point with readers and writers. Its presence alone costs no processing call. A USB or TDM endpoint does real work at the hardware boundary. |

**[One extra cable](../patchbay/SCOPE.md#add-one-cable) makes a split or a merge.** The player needs only the matrix. For a compatible local output and input, the compiler could give both ports access to the same storage. A read-only split may need no copy. When paths meet, the signal type determines how to combine them.

| Signal | One connection | When paths meet |
|---|---|---|
| Audio | One mono sample per frame | For a deliberate merge, [sum at unity gain](../patchbay/docs/adr/0002-separate-patching-from-processing.md#sum-audio-at-unity-gain) before the sink chain. A player can add a mixer or limiter. |
| MIDI | A count and ordered, timed records | Merge in time order. Keep an off then on at the same instant in that order. |
| Shared data | Named storage, possibly just one cell | Program order determines the observed value. Deliberate competing writers are welcome. |

On another core, consider an explicit bounded handoff. On another Pico, an audio path needs a real track and transport slots. A remote control needs an addressed message. Show the crossing where the musician connects it. [Existing firmware boundaries](../../docs/firmware-research/07-module-interface-decisions.md) · [Audio transport](BUFFERS.md#across-two-picos)

## One sequencer, several moments in time

One native sequencer can offer several independent ports. Recording and commands are sinks. Playback, generated notes and automation are sources. A live arp or timed effect can be used as a processor. Transport advances the engine independently of the connections. The sequencer owns its takes, edits, undo, scheduled work and spill. A stopped keyboard cannot stall a running loop. Two incoming cables must not advance its clock twice.

```text
Earlier in the interval                              Later
Sequencer playback ───► transpose ───► Sequencer recording input
```

An author can deliberately record a transformed copy of an earlier take. The new take can play on the next pass. The recording input cannot regenerate the event during this pass, so this connection needs no Return.

### Feedback you can see

Jill confirmed [a paired Return sink and source](docs/adr/0003-patch-sources-to-sinks.md) for deliberate public feedback. One Return adds one [processing tick](BUFFERS.md#one-processing-tick). Test order and offsets through the pair. Ordinary forward connections should carry the whole chain within the same tick.

```text
tick N      Harmony out → Return 1 in
tick N + 1                Return 1 out → Harmony in
```

**Q38 · Let the player make feedback.** A loop is a playable connection. Try a synth feeding a pitch detector whose MIDI output triggers that synth again. The loop crosses the two pages. The [GridPico MIDI precedent](https://github.com/NevynIt/gridpico/blob/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/api/local-router.md#L75-L77) allows deliberate loops and keeps explicit Off available. The [miniMIDI rehearsal](../patchbay/SCOPE.md#make-the-loop-visible) also covers audio and Panic.

**Q40 · The closing cable gets one tick.** When a new cable completes a loop that would otherwise feed back in the same tick, apply the connection and show its delay. The signal crosses that cable on the next tick. Keep forward paths in the current tick. A line drawn backwards, a path through an explicit Return or a recorder that only plays on a later pass needs no extra delay.

**Q43 and Q46 · Open the loop.** Keep the detector's MIDI cable to Synth 2. In one edit, replace the synth audio feeding the detector with the microphone. The automatic delay, its contents and its indication disappear together. New detector notes now travel in the same tick. Repeat with a manually placed Return and verify that its queued event arrives after one tick. A private feedback delay in a group can still operate at sample rate. Shared cells retain program order.

The return needs real storage. A tick of delay prevents same-tick recursion but a filter doubling every event can still overload later ticks. Measure recovery under sustained load, including an external loop the local plan cannot see. Separate bounded execution, access to controls and physical output protection. A delay alone establishes none of those guarantees.

### Stop at frame 8, fresh step due at frame 40

Jill confirmed the [cutoff at handoff](docs/adr/0002-stop-at-handoff.md). A prepared event and a delivered event can both still be inaudible.

| Where the step is when Stop becomes known | Result |
|---|---|
| Prepared in the sequencer | Suppress the new step. |
| Already accepted by DSP, still waiting for frame 40 | Let the destination play it. The sequencer has finished its part. |
| Rendered into audio | Let the sound decay. |

With the cable in place, let releases and both echoes triggered by an earlier hit reach the instrument. Show when the producer hands over the event and when the listener hears the result. Measure the extra time this can leave after Stop. For [Panic](docs/adr/0002-stop-at-handoff.md#panic-stays-engaged-until-resume), verify that musical output stays suspended while the musician repairs the wiring.

### Change a cable while a chord rings

**One score, three runs.** A single MIDI source sends C on to Glass and owes two note echoes. Stop the pattern before it emits C off or either echo. Keep a second cable to the recorder throughout. Change only the instrument connection, then let the source emit the release and both repeats with their own releases.

| Wiring when those messages are routed | Glass receives | Brass receives |
|---|---|---|
| Leave Glass connected | C off and both echoes with releases | Nothing |
| Disconnect Glass | Nothing further | Nothing |
| Disconnect Glass and connect brass | Nothing further | C off and both echoes with releases |

Every cable edit creates **zero musical events**. The unchanged recording path receives the same six messages including the first attack in each run. Glass may keep sounding when it misses C off. Reconnecting later sends no replay. A delay that already received audio can keep ringing. A note echo already accepted by a destination stays there.

The [patchbay](../patchbay/docs/adr/0002-separate-patching-from-processing.md) needs no note history. Repeat with sustain, fast repatching and a temporary audition. Check that a route edit alone allocates no per-note or per-echo state. Test loss of an entire device separately from a player switching off a matrix cell.

## What would run on the Pico?

**Proposal to measure.** Give the browser the authoring work. Give the Pico a small list of active operations and bounded buffers. All four [playing depths](PLAY.md#grow-one-performance) can use the same path.

```text
source → ordered chain → split → active connections → merge or mix → ordered chain → sink
```

1. **Build once.** Compile an instrument's private wiring, ordered VM phases and native calls. Expose its ports, controls, resource needs and which outputs depend on current inputs. Retain its editable source. The surface module can be native too.
2. **Patch on the device.** A tap can update a public route without the laptop or recompiling an instrument. [Apply accepted changes together at the next local tick](../patchbay/docs/adr/0002-separate-patching-from-processing.md#change-cables-together-at-the-next-tick). Compare the cost of checking only the affected connections with checking the full wiring. Report what actually changed and keep unrelated routes playing. A simple MIDI-only rig should need no synth voices or audio effect allocations.
3. **Run the prepared operations.** Process a source once, let compatible readers share the result, merge timed MIDI or mix audio before the sink chain. Keep state for active voices and effects. Advance autonomous sources even during an empty input interval. Test the SD player with prefetched events and a simulated storage stall.

**The main trade-off.** DSP proposed stable execution positions. Sequencer highlighted that a newly enabled connection can close a cycle. Compare fixed order with a small on-device reordering of genuinely independent operations when a cable changes. Pin shared readers and writers to their authored order. A cable pointing backward on a drawing is harmless by itself. Test a valid connection that disagrees with a fixed order as well as a true loop. Count the pads a player loses, time to apply a tap, storage cost and deadline misses. Avoid both per-sample graph searches and compiling every possible matrix combination.

The same connection description could drive the editor, compiler and debugger. A player can switch among wired outputs during a performance. Test a genuine cable edit separately, including what happens to held notes and a running take. Lua can still use [routed MIDI or a direct call](docs/adr/0005-allow-direct-control.md).

**Existing pieces** include [Prism's native operators and VM phases](../dsp-vm/examples/prism.rack#L28-L95), [an envelope follower](../dsp-vm/examples/sidechain.dsp), and [USB audio with MIDI input](../usb-descriptors/src/engine.hpp#L6-L22). The proposed graph, program-visible MIDI input and return of generated messages still need experiments. The parked [configuration compiler](../config-compiler/BRIEF.md) is a possible home for preparing portable plans.

### Can we hear or measure the cost?

**Evidence for caution.** On the [RP2040 Prism bench](../dsp-vm/docs/prism.md#the-full-instrument-under-usb-load), resolving calls before playback took the worst two-voice block from 2,365 to 786 µs on the same short score. A minute peaked at 788 µs with zero misses. The four-voice stress test missed six deadlines. These 64-frame measurements say nothing conclusive about the proposed 48-frame rig with a sequencer, MSP, reverb, echo and live patching.

Build up the same score from direct MIDI to Synth 2, then two audio destinations, then both chains and a running sequence. Check that the reverb runs once, both outputs contain it, and only the USB mix gets echo. Record high-water RAM, event counts, worst time per tick, misses and the cost of the edit itself. Test both a quiet rig and a burst at the moment of a route change. Keep storage writes, UI traffic and remote links visible in the measurements.

Use the same recording and virtual clock for three arrangements. Compare direct C++ calls, one mixed VM program and a graph of smaller native and VM nodes. Compare the same native chain wired directly and via the graph to isolate wiring overhead. Check audio samples, MIDI order and offsets, actual delivery times, RAM, copies and the worst processing interval. Exercise an idle keyboard, a complete syllable inside one block and a full output buffer during a release. Keep the [seven-event test](BUFFERS.md#one-block-three-writers) as a separate regression.

Keep the labs playable independently. Patchbay checks deliveries from supplied records and audio. DSP-VM checks the [messages a program emits](../dsp-vm/SCOPE.md#midi-signal-processing) and renders audio against the same events and simulated neighbours. Sequencer can replay the events with its own clock and compare the same take through direct and graph calls. Audio buffers can substitute a remote delay. Compare on Pico and Pico 2 before drawing conclusions about speed.

### What changed in discussion

See the [decision map](REVIEW.md#decision-map) for confirmed choices. The two scheduling ideas, tick duration, storage and measured limits remain experimental. The [interview by owner](REVIEW.md#interview-by-owner) separates routing from programming, playing and scheduling.
