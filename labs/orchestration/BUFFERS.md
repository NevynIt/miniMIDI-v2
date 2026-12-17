# What the player hears, what the rig remembers

[Midnight Glass](../ORCHESTRATION.md#midnight-glass) · [Review prompts](REVIEW.md) · [DSP vocabulary](../dsp-vm/GLOSSARY.md)

**Hold C, retrigger it and turn Colour.** The panel needs the current setting. A take needs the movements that got there. Recording the sound needs the samples.

| Information | What survives | Example |
|---|---|---|
| Current value | The latest applied setting until it changes | Colour, swing, a gate, a meter reading |
| Timed event | Each occurrence, its source, time and order | A release followed by an attack, a CC move, a queued launch |
| Stream | Consecutive samples at audio frame positions | Synth output, a remote delay return, a recorded mix |

These are musical distinctions. A single cell updated and read every sample can carry local modulation. Reading it occasionally only gives snapshots.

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

Repeat with a block boundary just before frame 24. Compare the event order and absolute frame positions. Observe when the patch first reads each value. A block-rate reader can respond later than a sample-rate reader. Compare native and WASM at equivalent settings. [Existing rack tests](../dsp-vm/tests/rack.cpp#L58-L72) cover the polyphonic retrigger. The [voice-event proposal](../../docs/firmware-research/10-voice-events.md#one-shared-test) supplies the note timings. The combined comparison above is new.

## One knob, several paths

```text
recorded move ─┐
physical knob ─┼─► MIDI routing ─┬─► Glass Colour ─► readback ─► panel
remote CC ─────┘                └─► recording port ─► sequencer

Pulse ─► shared tremolo ─► six Glass voices ─► audio track ─► recorder
```

- **MIDI** can use a patch's suggested CC in a standalone rig. In the integrated rig, Learn should replace a matching default visibly and once. Keep deliberate layers and return routes possible. Try an APC that echoes an LED update. Ordinary display feedback must create no new performance gesture.
- **Sequencer** records every event on one selected port. In the score above, route only the knob to that port to record 96. Route all three sources there to record 32, 96, 48. Glass can receive all three in either case. [Jill's Q1 decision](REVIEW.md#first-round-with-jill) puts this choice in routing.
- **Destination** applies each change and reports the result. Session makes that state available to reconnecting clients. Competing writers are welcome. Avoid restoring an earlier setting on Stop or guessing an equivalent parameter on an external synth.

## What is actually shared?

| Status | Evidence and consequence |
|---|---|
| **Running rack** | [Pulse and Glass](../dsp-vm/examples/ensemble.rack) use the rack's numbered buffers. Pulse writes tremolo to B2[0] before Glass reads it each sample. Voice controls occupy B3. CC74 drives the Colour parameter in R16. The [rack](../dsp-vm/src/rack.cpp#L45-L79) updates parameter registers. A name in a controller need never expose a register or buffer number. |
| **Local execution** | [Patch order](../dsp-vm/docs/adr/0010-single-core-patch-execution.md) matters. An earlier write can affect a later read in the same phase. Reading before the next write can produce feedback. [Persistent cells](../dsp-vm/src/package.cpp#L69-L83) retain contents across blocks. The rack [prepares streaming windows](../dsp-vm/src/rack.cpp#L185-L217) for each block. |
| **Recorded DSP target** | The [device map](../dsp-vm/docs/adr/0017-device-buffer-map.md) fixes capacity. [Installation](../dsp-vm/docs/adr/0019-link-named-buffers-at-installation.md) links named requirements, and activation binds local numbered windows. Private, instrument and device sharing have different lifetimes. Multiple declared writers may share writable cells. The [numeric rack prototype](../dsp-vm/docs/adr/0014-global-buffer-numbers.md) predates this design. |
| **Open across labs** | Reuse the idea of a named destination and observable value. The storage of Swing, control delivery, event representation and the public C++ interface remain open. No common allocator or globally meaningful buffer address is assumed. |

## Across two Picos

Matching names or numbers on two devices create no connection. A remote **control** travels as an addressed change. A remote **audio effect** receives a send and supplies a return. Its delay history stays on the effect board.

```text
musical beat ─► timestamped event ─► destination frame + order
local output ─► track window ─► assigned TDM lane and word ─► remote input
```

The [audio-buffers lab](../audio-buffers/BRIEF.md) explores track ownership, clock drift, latency, recovery and logical TDM framing. A **time slot** holds an interval of a rotating audio track. A **TDM slot** is one word position on one lane within a wire frame. Neither determines the DSP block size or the length of a beat.

**Proposed handoff test.** Read a block spanning a ring wrap with one impulse in the first frame after the wrap. Two readers should each see it once at the expected frame. Keep local modulation alive. Present one continuous block to DSP with one block and one postblock pass. Inject delay and clock drift in the simulator, then measure end-to-end offsets and recovery. Let MIDI, sequencer and DSP use local stand-ins in parallel.

The [original design evidence](../dsp-vm/docs/original-buffers.md) distinguishes working storage from I/O timing. [Device-local tracks](../dsp-vm/docs/adr/0018-device-local-audio-tracks.md) describe the target handoff. The [v2 wire proposal](../../docs/firmware-research/08-tdm-peer-transport.md) explores carrying PCM and message fragments together. Physical timing, transfer format and cross-board synchronization still need separate validation.
