# A keyboard, a microphone and one VM

**Hold C4 → D4, F♯4, A4.** Move CC1 past 63. F♯ releases and F starts. D and A keep ringing. Hold G4 too and both chords share one A4. Release either key first. The last finger releases A4.

[Open Studio](http://localhost:8101/studio.html?patch=harmony) · [MIDI assembly guide](http://localhost:8101/guide.html#midi) · [Review scores](../SCOPE.md#midi-signal-processing)

## Play the seven programs

| Program | Try it | Where the choice lives |
|---|---|---|
| [Harmony](../examples/harmony.rack) | Press **A** on the computer keyboard. Add **G**. Move Minor. Try the [Glass variation](http://localhost:8101/studio.html?patch=harmony&sound=glass). | One input keyboard, remembered pitches, shared-note counts and a six-voice FM chime instrument. |
| [Strum](../examples/strum.rack) | Put one keyboard on **keys** and a second on **hits**. Change C–E–G to C–E♭–G between hits. | The filter remembers the whole chord and the pitches of its last strike. |
| [Vocal Bass](../examples/vocal.rack) | **Listen** plays two synthetic syllables. Select Microphone with headphones, hold C4 and sing. | One detector drives stereo monitoring, C2 gates and CC74. Shared Pulse sets tremolo. CC71 changes threshold. CC72 controls the minimum gate and lower release threshold. |
| [Highest](../examples/highest.rack) | Strike C, E and G together. Let the two lower notes go first. | A whole-window scan selects G. A shared count changes FM brightness as fingers lift. |
| [Split](../examples/split.rack) | Play below C4, then above. Inspect the voice number on each emit. | Assembly assigns voices 1–3 and 4–6. Voice 0 delegates to the built-in allocator. |
| [Clock Glow](../examples/clock.rack) | Send Clock on **transport** and tap **keys** for depth. Send Stop. | Clock intervals set a tremolo cycle per quarter note. Modulation continues at the last rate. |
| [Pulse](../examples/pulse.rack) | Press Play and leave the keys alone. Capture and inspect Count. | Light reads the last Pulse value and emits changed CC74 values. A portless oscillator advances the next value. A sink counts actions. No audio lanes. |

The examples make their own musical choices. Harmony keeps one key map and one reference count per output pitch. Use a single input channel for this example. Strum has a single strumming gate. The default Vocal Bass hold is 1,440 frames, 30 ms at 48 kHz. Set Stretch to zero to see raw crossings. A rise and fall within one tick can trigger both voice hooks before a single sample sounds.

## Write a filter

Paste this into Studio's **Edit assembly** and compile. It transposes both attacks and releases. All other messages stop here.

```asm
@part Up - mute
.in midi keys
.out midi notes
.group m auto midi
block:
  each m, keys, notes
    iadd m.key, 2
    emit notes, m
  end
  ret
```

The monitor shows the result. **Connect MIDI** assigns a physical source to a named local input. Choose a local output and an external destination to send it live. Monitor only is the default on loading a patch. An open MIDI connection can feed back if the receiving app routes the same messages back in.

- The first named port replaces the default audio layout. Each direction supports up to eight audio channels and eight MIDI ports. Audio starts at zero, MIDI at one. Use `.io 0 0` for no signal ports. Existing audio programs still use `.io`.
- `each m, *` scans all inputs in delivery order. The assembler emits ordinary instructions and allocates temporary registers. `m.status`, `data1`, `data2`, `length`, `port`, `time`, `channel`, `voice` and `original` use nine consecutive registers. Key and CC alias data1. Velocity and value alias data2. Original holds the initial status for channel edits.
- `make m, note_on, 1` starts a fresh message. `lit m.key, Fs4` selects 66. `to7 m.velocity, level` explicitly converts a normalized signal. `emit destination, m` copies the working message into the output list. Destination can be a named output or a register.
- Follow both parts with `@route Up.notes Keys` to play a declared instrument, or `@route Up.notes Filter.keys` to feed a later free-running part. Local producers run a full window in declaration order, then the receiving instruments apply their batches and render. Shared writes are visible immediately in execution order. Local routes bind at package load. Public connections, explicit returns and cross-board transport belong to Patchbay.
- Supplied inputs retain offsets and order. The host gives the program the complete window, including zero events. Generated messages leave in append order at handoff. No generated frame scheduler runs. A sample marker tells you where a trigger happened. Desktop audio uses 128 frames, the USB kit uses 64, and the tests also run 48.

### Follow the second strike

1. Open Vocal Bass. Look for the two bass attacks on the **MIDI out** lane. The gold bars show CC values. Click the second attack, then Step. **MIDI output words** now contains the new record.
2. Select a register and use **Last writer**. Follow the pitch back to the held key or follow level through the sample code. The monitor reports the last input loaded, when available. It cannot infer every cause of a note. Markers at the same instant have separate buttons below the plot.
3. Pick an input button. Edit the key, velocity or frame within that block and fork. **Compare A/B** reuses the recorded audio input. Edit the matching release too if needed. The original and up to three branches share the existing 16 MiB trace budget.
4. In **Debug**, add an attack, release, CC threshold, overflow or voice-assignment breakpoint. Live steps run forward. **Review trace** enables Back. **Return to live** restores the parked instruction. Replaying a trace simulates actions. **Send this batch** explicitly auditions the selected output on an external device. Include a release.

The host can bind `VM::onAction` to an available operation. The instruction counts calls and passes one integer to the callback. Studio uses counters. The native recorder suppresses callbacks during reconstruction and requires an explicit audition to enable them again. Pico builds omit origin and debugger tracking.

## Bounded storage and failure

`.capacity N` reserves 1–128 complete records per declared MIDI direction, default 64. One 8-byte record contains status, two data bytes, length, local port, original frame offset, optional voice and a validity flag. Counts and drops live outside the payload. All outputs of an instance use one append list. Audio and MIDI use the same sample storage type and rack allocation budget. The prototype sizes vectors at activation. A physical SRAM, flash and PSRAM pool map remains a separate device integration.

| Word | Low byte | High byte |
|---|---|---|
| 0 | Status | Data 1 |
| 1 | Data 2 | Length |
| 2 | Local port | Supplied offset |
| 3 | Voice | Invalid flag |

Read input words with `mread`. Use `mpeek` and `mpoke` on pending output. The access is exact even in floating builds. Writes cannot extend a list. A downstream program sees only the final valid records. An out-of-range access faults the part and discards its pending output. Earlier shared writes remain. A bad port rejects just that record. A full buffer drops the excess, even a release. Check `mroom` before a chord and `mfailed` afterwards.

A 192-byte buffer can hold 24 of these records. A four-byte USB packet alone would fit 48 and leave no room for all local metadata. A 16-note triad burst needs 48 records. The tests fill 24, 47, 48 and 64 slots with both attacks and releases. At 47 the 48th record is lost. At 64 the payload is 512 bytes per direction across all four numeric profiles. A zero-port writer saves one 256-sample output lane compared with a muted default generator, 512 bytes in Fixed16. A local connection copies a complete record per delivery. A merge keeps the local input number and loses physical keyboard identity.

The short-message format handles defined MIDI 1.0 channel, System Common and Real-Time messages. Note On with velocity zero remains distinguishable from Note Off. SysEx would require fragment boundaries, a separate byte budget, handling real-time bytes during the transfer and a policy for partial transfers. Long SysEx and MIDI 2.0 remain outside this encoding.

## What the tests measured

Run from the lab directory after building the host and web profiles.

```sh
build-FIXED16/cli trace examples/harmony.rack 0 -1
build-FIXED16/midi_bench
node tests/msp.mjs
python3 tests/msp.py
```

[Native tests](../tests/msp.cpp) cover short statuses, held-key changes, retriggers, chord sharing, burst limits, invalid records, failed instances, whole-window filtering, two keyboards, action isolation and timing. [WASM tests](../tests/msp.mjs) compare every MIDI byte, emitting instruction, occurrence and output sample of a seven-window Harmony score with the PC run. They check the two generated syllables at 32, 44.1, 48 and 96 kHz. [Browser checks](../tests/msp.py) use simulated Web MIDI devices and a real AudioWorklet. The external receiver gets three attacks and three releases, with no replay duplicates.

### Host measurements

[Benchmark source](../tests/midi_bench.cpp) · Linux x86-64, release build, 32-bit phase, 48 frames at 48 kHz. Values are median nanoseconds per window over seven timed runs. The native references verify matching outputs before timing. These measurements exclude the operating system's audio and MIDI devices.

| Work per window | Fixed16 | Fixed32 | Float32 | Float64 |
|---|---:|---:|---:|---:|
| Native fixed triads | 11.5 | 11.1 | 12.4 | 12.2 |
| VM explicit loop | 429.0 | 399.0 | 390.1 | 418.3 |
| VM each | 478.0 | 455.9 | 457.4 | 483.3 |
| VM each, empty | 17.8 | 16.7 | 17.5 | 17.1 |
| One VM sample per record | 407.5 | 391.0 | 401.9 | 432.6 |
| Native C7 action sink | 5.0 | 7.1 | 5.0 | 12.3 |
| VM C7 action sink | 356.1 | 484.7 | 364.2 | 554.9 |
| Native voice detector and stereo | 111.8 | 109.8 | 88.2 | 99.3 |
| One mixed VM | 2,249.3 | 2,220.7 | 2,412.2 | 2,560.8 |
| Separate audio and MIDI VMs | 2,943.2 | 2,776.3 | 2,897.4 | 2,928.8 |

The triad test transforms seven notes plus one ignored CC into 21 records. It measures the fixed chord loop, excluding the full Harmony patch's held-note accounting and synth. The explicit loop used 64 instruction bytes and 101 steps. The shorthand used 76 bytes and 134 steps, including the port check. One sample per event worked for the filter but needed a dummy frame on an empty input. A common block loop lets a mixed patch keep its audio frame count independent of MIDI activity.

The vocal comparison uses the same held key, pulses and constant modulation value. The split implementation copies the envelope between the two calls. The single program is faster in all four profiles. Keep `each` as the default authoring form. Consider compiled operations for expensive sample processing once measured on target. A chain of one, three and six transposers took 0.26, 0.49 and 0.81 µs in Fixed16. A hit supplied at frame 30 arrived after all six within the same call.

| Complete rack | Fixed16 | Fixed32 | Float32 | Float64 |
|---|---:|---:|---:|---:|
| Harmony package load peak, bytes | 59,457 | 63,333 | 62,773 | 74,269 |
| Vocal Bass package load peak, bytes | 56,042 | 58,640 | 58,320 | 65,704 |
| Harmony longest 48-frame render, µs | 16.2 | 15.5 | 19.8 | 22.2 |
| Vocal Bass longest 48-frame render, µs | 5.4 | 5.5 | 14.8 | 7.4 |

Peak bytes count ordinary C++ heap requests during package loading with host tracing enabled. Add 4,616 bytes for the rack object. This excludes the caller's image, allocator overhead and stack. The host reported zero playback allocations and zero missed block deadlines in 1,000 windows per combination of rack, profile and size (48, 64 and 128 frames). These are observed maxima on a shared host. They give no guarantee of Pico performance or USB latency.

## Two USB firmware images

`tools/boards.sh` builds [Harmony](../examples/harmony.rack) into both stock boards, using Fixed16 signals and 32-bit phase. It stages the [USB lab](../../usb-descriptors/) in an ignored build directory and reuses the [external engine](../pico/usb/engine.cpp). The USB service runs on core 0. All patches run on one DSP core. The embedded package is fixed at build time.

| Image | Target reported by picotool | ELF text | ELF BSS |
|---|---|---:|---:|
| [Pico](../artifacts/dsp-vm-pico-rp2040.uf2) | rp2040 | 139,368 B | 63,392 B |
| [Pico 2](../artifacts/dsp-vm-pico2-rp2350.uf2) | rp2350-arm-s | 134,836 B | 62,744 B |

The [USB host fixture](../tests/usb_harmony.cpp) runs the actual adapter and embedded package, verifies return packets, the chord switch, shared A4, stereo audio and the release tail. Both files passed target inspection. Physical USB enumeration, return latency and execution margins on these images still need a hardware run. Earlier Prism board measurements apply only to that earlier firmware.
