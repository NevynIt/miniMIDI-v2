# From routed notes to instrument voices

**Discussion draft for the MIDI processor, sequencer, synth engine and DSP VM.** The shared decision concerns how an instrument receives a performance. The [contract owner](../../firmware/contracts/README.md) would publish accepted types and conformance fixtures separately.

## What exists

The original miniMIDI had [envelope logic](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/envelope.h#L37-L75) and [scripted attack, release and stop entry points](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/wave_script_wave.h#L49-L62). The [USB audio test](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_Audio.cpp#L34-L99) triggered envelopes on a timer and used encoders for pitch. [App initialization](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/App.cpp#L152-L158) lists the instrument and MIDI connection as unfinished. The separate [synth wrapper](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Synth.cpp#L13-L27) calls the [pico_synth_ex interface](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Synth.h#L4-L14).

## Instrument model agreed for the DSP experiment

```text
Keyboard or sequencer → MIDI router → timed musical events
                                           ├─ Bass instrument · 1 voice
                                           └─ Pad instrument  · 6 voices
                                                     ↓
                                            voice allocation
                                                     ↓
                                 predefined shared cells for each voice
                                                     ↓
                                  one copy of the pad patch per voice
```

The same routed performance can play both instruments. Each instrument chooses its patch, polyphony, allocation policy and voice wiring. One voice may run a complex patch with several parts. See the [DSP decision](../../labs/dsp-vm/docs/adr/0015-instrument-voices.md). A shared firmware API remains a proposal.

| Owner | Proposed contract |
|---|---|
| [MIDI Router](../../firmware/modules/midi_router/README.md) | Match source, connection generation, cable and channel. Route each note to its destination and remember the delivered pitch and note identity through release. Normalize velocity-zero Note On to release. Preserve explicit release velocity. |
| [Audio Graph](../../firmware/modules/audio_graph/README.md) | Turn timestamps into offsets within the audio block. Supply a bounded list in frame order with a stable order for coincident events. A full queue or device disconnect needs a bounded way to release affected notes. |
| [Instrument](../../firmware/modules/reference_synth/README.md) | Allocate or reuse a voice, track pedal and key ownership, write its wired cells and deliver its triggers. Keep a note identity separate from a reusable voice number. |
| Voice patch | Read controls from the assigned cells. Generate the sound and its release tail. Scripted and compiled generators can exchange values through the same shared buffers. |

A possible layout gives voice 0 the cells `B3[0..2]` for note, velocity and gate, voice 1 the cells `B3[3..5]` and so on. The author chooses the addresses. Another instrument reading the same cells follows those changes. The router can send the same notes to two instruments even if they use different addresses.

Use the [existing event vocabulary](../firmware-atlas.html#piano-sustain) and [scoped release rules](02-midi-and-surfaces.md). The common data must express note-on, note-off, pedal changes and scoped cleanup. A note identity links an attack to its release independently of voice allocation. A held key can outlive a stolen voice. A release tail can outlive its key.

## One shared test

In a 64-frame block, send these events to two instruments. Use identical pitch and velocity for both attacks.

| Frame | Ordered events | Evidence |
|---:|---|---|
| 4 | Note On C4, identity A | Both instruments receive the attack before rendering frame 4. |
| 24 | Note Off A, then Note On C4, identity B | Both transitions arrive in order. The note, velocity and gate after frame 24 can look identical to frame 23. |
| 48 | Note Off B | The correct note is released. Each instrument controls its own tail. |

Compare the delivered events, timing and identities across instruments. Different instruments may sound different. Repeat with the block split across two calls, then with two sources playing C4 and only one disconnecting. A debugger should reproduce the same event sequence after seeking.

## Agreed behavior for the DSP experiment

- For each event, update the voice cells and then dispatch the corresponding attack or release before handling the next event. In the example above, a single mono voice receives a second attack even though the gate finishes high. A patch polling only the gate would miss it. A polyphonic instrument can assign B to a different voice.
- Record event order, assignments and the control writes for replay. Check that the release of a stolen note cannot silence its replacement.
- Default to a free voice, then the earliest to enter release, then the oldest held voice. Allow other allocation policies. A voice can explicitly signal completion after its release tail or keep running for modulation.
- In Live, a [faulted VM](../../labs/dsp-vm/docs/adr/0013-live-fault-recovery.md) can start fresh on a new note assignment. Never automatically retry the failed note.
- Keep [one instrument and patch model](../../labs/dsp-vm/docs/adr/0016-synthesis-in-patches.md). Offer optional compiled generators for costly loops alongside programmable DSP code. Both read the same bindings and expose persistent state through declared registers and buffers for tracing. The [matched render comparison](../../labs/dsp-vm/docs/voice-bench.md) tests the performance motivation. It leaves the operator list and firmware contract open.
