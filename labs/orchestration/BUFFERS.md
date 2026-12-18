# What the player hears, what the rig remembers

[Midnight Glass](../ORCHESTRATION.md#midnight-glass) · [Review prompts](REVIEW.md) · [DSP vocabulary](../dsp-vm/GLOSSARY.md)

**Hold C, retrigger it and turn Colour.** The panel needs the current setting. A take needs the movements that got there. Recording the sound needs the samples.

| Information | What survives | Example |
|---|---|---|
| Current value | The latest applied setting until it changes | Colour, swing, a gate, a meter reading |
| Timed event | Each occurrence, its source, time and order | A release followed by an attack, a CC move, a queued launch |
| Audio stream | Consecutive samples at audio frame positions | Synth output, a remote delay return, a recorded mix |

These are musical distinctions. A single cell updated and read every sample can carry local modulation. Reading it occasionally only gives snapshots.

## One processing tick

Jill proposes a common **1 ms processing tick** on a board. At 48 kHz it spans **48 audio frames**, numbered 0–47. TDM has its own wire frames. The sequencer still follows musical time, including tempo changes, unequal loops and independent drift. A tick sets the work deadline. Music can change at any offset inside it.

```text
Processing tick N                                  N + 1
0         12              30       36          47 │ 0
│          ↑               ↑        ↑             │
│      arp step        mic onset  new chord       │
│      old chord       bass on                    │
```

**Rehearsal from the sequencer and DSP reviews.** Start on C major. Queue the next arp step at offset 12, detect a syllable at 30 and change to D major at 36. The arp uses the old chord at 12. A bass synth scheduled after the detector can start at 30 in the same buffered interval. Repatch an unrelated output and compare the uninterrupted path's notes, shared reads and audio samples with the first run.

- **Collect once.** Take a complete input window and attach timing to the records. Run each forward stage against that same interval, including MIDI created by earlier stages. Avoid adding another millisecond per processor. A whole-window filter may deliberately look ahead. An arp merges scheduled actions and input changes in time order.
- **Keep time inside the tick.** Preserve event offsets and order for ties. A release followed by an attack is still two events. A reader that already rendered those samples cannot go back. Measure collection, computation and delivery separately. Log what happens to late live input and remote packets.
- **Keep a stable view of moving sound.** Present the current complete input and a writable output for the interval. Publish completed output and advance the windows. The same buffer names now refer to the next range. Test continuity at ring wrap. Compare moving a view with copying samples.
- **Keep local writes immediate.** A persistent shared cell holds the latest write in execution order. If a producer processes all 48 samples, its write at offset 36 is already present when a later program begins offset 0. For a changing signal such as Pulse use an audio stream or interleave the reader and writer per sample inside a group. For ordered changes use events. Keep a plain cell for the current value.

Jill's [original firmware](../dsp-vm/docs/original-buffers.md#what-ran-in-the-original-code) used 48-sample time slots. The [USB lab](../usb-descriptors/docs/design.md#timing) services audio at a 1 ms cadence with 47–49 frames per packet, queues and 64-frame DSP blocks. An aligned local tick still needs adapters at clock boundaries. Compare the 48-frame plan with that 64-frame baseline before changing the firmware.

## One block, three writers

This short score is a **proposed comparison**, separate from the playable jam. Use a simulated 64-frame block, no pedal, harmony or arp, and one route to Glass. Feed each lab the inputs at its own boundary. Frames are zero-based. The second board is simulated at the receiver.

| Frame | Input in delivery order | What to check |
|---:|---|---|
| 4 | C4 on, key 60, velocity 101 | Attack A |
| 8 | Recorded CC74 = 32 | Colour follows the take |
| 20 | Local knob CC74 = 96 | Colour follows the player |
| 24 | C4 off, then C4 on with the same velocity | Release A, then attack B, even if a single gate ends high |
| 40 | Another board sends CC74 = 48 | Colour follows that board |
| 48 | C4 off | Release B. The sound can decay. |

Expect **four ordered note events and three logical Colour changes**. The final MIDI value is 48. Glass maps it into its own range for each voice. Count each logical change once even when several voices use it. A correct final value alone can hide a duplicate binding or a lost transition. Keep rendering beyond this block to assess the release.

Repeat with a block boundary just before frame 24. Also replay with 48-frame ticks. The last release lands at offset 0 of tick two. Compare the event order and absolute frame positions. Observe when the patch first reads each value. A block-rate reader can respond later than a sample-rate reader. Compare native and WASM at equivalent settings. [Existing rack tests](../dsp-vm/tests/rack.cpp#L58-L72) cover the polyphonic retrigger. The [voice-event proposal](../../docs/firmware-research/10-voice-events.md#one-shared-test) supplies the note timings. The combined comparison above is new.

## MIDI processing windows

The score specifies the events **at the receiver**. A live MIDI filter can collect events over a short interval before dispatch. Measure that delay across a chain. Keep the time of the original event, its position in the ordered stream and its actual delivery time distinguishable. Align the local MIDI window and audio block in the first experiment. Keep separate boundaries as a comparison.

Jill confirmed that a filter may [inspect its whole window](../dsp-vm/docs/adr/0022-expose-the-whole-window.md) before emitting a message. A program that plays only the highest attack in each window can give different results for `[C E G]` and `[C E] [G]`. Preserve the grouping when comparing runs of that program. The seven-event score above uses a direct route and keeps the same result across block splits.

Skip empty time positions. A zero data byte still belongs to a message. Keep two events with the same timestamp in order. A harmonizer can retain state even across empty windows. The Pico experiment starts with one regular interval to keep scheduling simple.

```text
input records         filter             output records
C on            ──►   Harmony   ──►      D on, F♯ on, A on
empty           ──►   held gate ──►      empty
C off           ──►   Harmony   ──►      D off, F♯ off, A off
```

The empty row describes Harmony. Another program may [produce MIDI with no incoming messages](../dsp-vm/docs/adr/0022-expose-the-whole-window.md#no-incoming-messages). For example, it could read Pulse once per interval and send controller changes to a second instrument. The program decides when a change merits a message.

Each buffer has its own capacity and count of valid events. Try the existing DSP-VM assembly and execution flow first. One candidate puts a local output number on each result in a single stream. The patchbay translates that selection into connections. Compare with separate output buffers, especially when paths rejoin. These are MIDI experiments. The running audio rack still uses its existing event and sample paths.

## One note shaped by three keys

Jill confirmed [direct sharing of local values between MSP and DSP](../dsp-vm/docs/adr/0023-share-local-values-with-dsp.md). In the [proposed rehearsal](../dsp-vm/SCOPE.md#use-the-whole-window), a filter sends G on and G off through MIDI. It also writes the held-key count to a shared buffer. A variant of Glass reads that count to change brightness as C and E lift. Only the two note events reach the recording port unless the player also routes explicit count messages there.

On one core, the author can place MSP before DSP. If MSP writes 3 and Glass reads that cell next, Glass sees 3. An intervening write can change the result. Log placement, execution order and the actual reads. Jill wants the programs to follow that order without extra synchronization around a note attack. Communication between cores is a separate concern.

## Could one patch do both?

Jill agreed that a single program should be able to use audio input, MIDI input and shared buffers to produce audio and MIDI. In the [voice and bass rehearsal](../dsp-vm/SCOPE.md#play-the-bass-with-your-voice), the voice sets the rhythm, a held key selects the pitch and Pulse shapes the audio. The author can try using one envelope for the sound, notes and CCs.

The existing [DSP model](../dsp-vm/docs/adr/0010-single-core-patch-execution.md) offers block, sample and postblock phases. Test how a patch can write ordered events during processing and leave delivery to the rig. Explore a common patchbay by binding compatible local inputs and outputs to the same storage. Keep the timing and storage needs of each signal visible. The [wider graph proposal](GRAPH.md) also includes resource nodes, hardware endpoints and native engines.

## One knob, several paths

```text
recorded move ─┐
physical knob ─┼─► MIDI routing ─┬─► Glass Colour ─► readback ─► panel
remote CC ─────┘                └─► recording port ─► sequencer

Pulse ─► shared tremolo ─► six Glass voices ─► audio track ─► recorder
```

- **Surface** chooses the outgoing CC. [Keep that map when switching instruments](PLAY.md#change-only-what-you-choose) unless the player requests another setup. The receiving patch decides whether a CC affects a parameter. Test Learn and echoed LED messages with the surface.
- **Patchbay** delivers each event through the active connections, including deliberate layers. It has no opinion about the last writer or the meaning of CC74.
- **Sequencer** records every event on one selected port. In the score above, route only the knob to that port to record 96. Route all three sources there to record 32, 96, 48. Glass can receive all three in either case. [Jill's Q1 decision](REVIEW.md#first-round-with-jill) puts this choice in routing.
- **Destination** applies each change and reports the result. Session makes that state available to reconnecting clients. Competing writers are welcome. Avoid restoring an earlier setting on Stop or guessing an equivalent parameter on an external synth.

A [MIDI filter](../dsp-vm/GLOSSARY.md#midi-signal-processing) can transform messages between two connections. The recorder receives the processed source by default. Choose the original source before the chain to record the unprocessed performance. A destination's current setting alone supplies no history. A [direct API call](docs/adr/0005-allow-direct-control.md) can change a setting without sending any MIDI event. The panel module owns the display and follows the applied values it receives.

## What is actually shared?

| Status | Evidence and consequence |
|---|---|
| **Running rack** | [Pulse and Glass](../dsp-vm/examples/ensemble.rack) use the rack's numbered buffers. Pulse writes tremolo to B2[0] before Glass reads it each sample. Voice controls occupy B3. CC74 drives the Colour parameter in R16. The [rack](../dsp-vm/src/rack.cpp#L45-L79) updates parameter registers. A name in a controller need never expose a register or buffer number. |
| **Local execution** | [Patch order](../dsp-vm/docs/adr/0010-single-core-patch-execution.md) matters. An earlier write can affect a later read in the same phase. Reading before the next write can produce feedback. [Persistent cells](../dsp-vm/src/package.cpp#L69-L83) retain contents across blocks. The rack [prepares streaming windows](../dsp-vm/src/rack.cpp#L185-L217) for each block. |
| **Recorded DSP target** | The [device map](../dsp-vm/docs/adr/0017-device-buffer-map.md) fixes capacity. [Installation](../dsp-vm/docs/adr/0019-link-named-buffers-at-installation.md) links named requirements, and activation binds local numbered windows. Private, instrument and device sharing have different lifetimes. Multiple declared writers may share writable cells. The [numeric rack prototype](../dsp-vm/docs/adr/0014-global-buffer-numbers.md) predates this design. |
| **Open across labs** | Reuse the idea of a named destination and observable value. The storage of Swing, control delivery, event representation and the public C++ interface remain open. No common allocator or globally meaningful buffer address is assumed. |

## Across two Picos

Matching names or numbers on two devices create no connection. A remote **control** travels as an addressed change. A remote **audio effect** receives a send and supplies a return. Its delay history stays on the effect board.

**Jill's virtual MIDI port.** Configure one paired path. On board A, tap P-85 → Board B. On board B, tap From A → Synth 2. Carry the ordered events and their port identity across the link. A second path may return the sound. Each board sees local endpoints. Configuring a send alone creates no return route.

```text
musical beat ─► timestamped event ─► destination frame + order
local output ─► track window ─► assigned TDM lane and word ─► remote input
MIDI sink A  ─► addressed messages over the link ─► MIDI source B
```

Try a simultaneous release and retrigger alongside streamed audio. Split one packet across a tick boundary, then interrupt the link. Check arrival order, missing releases, queue capacity, recovery and audio continuity. Measure send-to-receive delay. A shared physical clock alone cannot guarantee same-tick processing on another board.

The [audio-buffers lab](../audio-buffers/BRIEF.md) explores track ownership, clock drift, latency, recovery, logical framing, physical TDM and inter-board messages. A **time slot** holds an interval of a rotating audio track. A **TDM slot** is one word position on one lane within a wire frame. Neither determines the DSP block size or the length of a beat.

**Proposed handoff test.** Read a block spanning a ring wrap with one impulse in the first frame after the wrap. Two readers should each see it once at the expected frame. Keep local modulation alive. Present one continuous block to DSP with one block and one postblock pass. Inject delay and clock drift in the simulator, then measure end-to-end offsets and recovery. Let Patchbay, sequencer and DSP-VM use local stand-ins in parallel.

The [original design evidence](../dsp-vm/docs/original-buffers.md) distinguishes working storage from I/O timing. [Device-local tracks](../dsp-vm/docs/adr/0018-device-local-audio-tracks.md) describe the target handoff. The [v2 wire proposal](../../docs/firmware-research/08-tdm-peer-transport.md) explores carrying PCM and message fragments together. Physical timing, transfer format and cross-board synchronization still need separate validation.
