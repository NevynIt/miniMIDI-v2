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

[Benchmark source](../tests/midi_bench.cpp) · Linux x86-64, release build, 32-bit phase, 48 frames at 48 kHz. Each invocation times seven batches and reports the median nanoseconds per window. The table gives the median of five invocations per profile. The native references verify matching outputs before timing. These measurements exclude the operating system's audio and MIDI devices.

| Work per window | Fixed16 | Fixed32 | Float32 | Float64 |
|---|---:|---:|---:|---:|
| Native fixed triads | 11.4 | 11.3 | 11.2 | 12.0 |
| VM explicit loop | 262.0 | 268.0 | 266.5 | 280.2 |
| VM each | 323.7 | 328.7 | 329.2 | 331.8 |
| VM each, empty | 13.0 | 12.5 | 12.9 | 12.8 |
| One VM sample per record | 279.2 | 285.8 | 293.5 | 297.5 |
| Native C7 action sink | 5.2 | 6.1 | 7.1 | 6.0 |
| VM C7 action sink | 256.4 | 256.4 | 310.6 | 254.9 |
| Native voice detector and stereo | 113.3 | 116.4 | 85.2 | 96.2 |
| One mixed VM | 1,433.6 | 1,431.3 | 1,505.5 | 1,533.8 |
| Separate audio and MIDI VMs | 1,810.3 | 1,878.6 | 1,948.5 | 1,985.4 |

The triad test transforms seven notes plus one ignored CC into 21 records. It measures the fixed chord loop, excluding the full Harmony patch's held-note accounting and synth. The explicit loop used 64 instruction bytes and 101 steps. The shorthand used 76 bytes and 134 steps, including the port check. One sample per event worked for the filter but needed a dummy frame on an empty input. A common block loop lets a mixed patch keep its audio frame count independent of MIDI activity.

The vocal comparison uses the same held key, pulses and constant modulation value. The split implementation copies the envelope between the two calls. The single program had a lower median in all four profiles. The ranges overlapped on this shared host. Keep `each` as the default authoring form. Consider compiled operations for expensive sample processing once measured on target. A chain of one, three and six transposers took 0.24, 0.41 and 0.66 µs in Fixed16. A hit supplied at frame 30 arrived after all six within the same call.

| Complete rack | Fixed16 | Fixed32 | Float32 | Float64 |
|---|---:|---:|---:|---:|
| Harmony package load peak, bytes | 59,725 | 63,633 | 63,073 | 74,645 |
| Vocal Bass package load peak, bytes | 56,042 | 58,640 | 58,320 | 65,704 |
| Harmony longest 48-frame render, µs | 5.4 | 14.2 | 24.1 | 19.0 |
| Vocal Bass longest 48-frame render, µs | 4.3 | 4.2 | 6.7 | 7.2 |

Peak bytes count ordinary C++ heap requests during package loading with host tracing enabled. Add 4,616 bytes for the rack object. This excludes the caller's image, allocator overhead and stack. The host reported zero playback allocations and zero missed block deadlines in each of five runs of 1,000 windows per combination of rack, profile and size (48, 64 and 128 frames). These are observed maxima on a shared host. They give no guarantee of Pico performance or USB latency.

## Two USB firmware images

`tools/boards.sh` builds [Harmony](../examples/harmony.rack) into both stock boards, using Fixed16 signals and 32-bit phase. It stages the [USB lab](../../usb-descriptors/) in an ignored build directory and reuses the [external engine](../pico/usb/engine.cpp). The USB service runs on core 0. All patches run on one DSP core. The embedded package is fixed at build time.

| Image | Target reported by picotool | ELF text | ELF BSS |
|---|---|---:|---:|
| [Pico](../artifacts/dsp-vm-pico-rp2040.uf2) | rp2040 | 140,868 B | 63,392 B |
| [Pico 2](../artifacts/dsp-vm-pico2-rp2350.uf2) | rp2350-arm-s | 135,784 B | 62,748 B |

The [USB host fixture](../tests/usb_harmony.cpp) tests the embedded package, return packets, shared A4, stereo audio, six voices and release tails. Both flash files passed target inspection. The physical run below used the same source and patch in SRAM. Flash execution and RP2350 hardware timing remain untested.

## Harmony on the RP2040

**The updated patch met every deadline in the six-voice score.** Hold C4, move CC1, release with velocity zero, then play C4 and G4 together. Their shared A4 stays up until both keys lift. Finally press C4 and D4 together and change both thirds with CC1.

One stock RP2040 ran the release SRAM build at 125 MHz with SDK 2.1.1. The USB host recorded stereo PCM16 at 48 kHz. Each DSP block of 64 frames gets 1,333 or 1,334 µs. I alternated the original build (`d90c98c`) and the updated build five times, rebooting between takes. Each four-second recording includes 14 input messages and 34 expected returns.

| Per take, median [range] | Original | Updated |
|---|---:|---:|
| Longest block including service time, µs | 2,212 [2,210–2,214] | 1,103 [1,103–1,105] |
| Longest engine call, µs | 2,200 [2,199–2,202] | 1,091 [1,091–1,092] |
| DSP core busy, % | 38.12 [38.12–38.15] | 31.85 [31.83–31.87] |
| Median USB MIDI round trip, ms | 2.37 [2.11–2.70] | 2.29 [1.59–2.60] |
| Missed blocks, all five takes | 15 of 13,940 | 0 of 13,946 |
| Capture underruns, all five takes | 2 | 0 |

Counters cover the score after capture starts, from about 150 ms to 3.87 s. The original also missed a block on each USB mount. The update missed none on mount. Round trip runs from the host RawMIDI write to reading the entire reply. Its ranges overlap. The test checks every MIDI byte, left and right equality, the recorded pitches, clipping and final silence.

**Where the time went.** Changing CC1 used to scan all 128 keys. Harmony now spends 16 cells on counts, one per eight keys, and skips empty ranges. The interpreter keeps a hook in one call until it returns, with the same checks and single-step boundaries. Fixed16 at 48 kHz uses one compile-time pitch table. A private native chain can finish each voice in turn after the last event. The adapter sums a mono rack once for both USB lanes.

### How hard can you hit it?

Each burst arrives as one RawMIDI write. These are peak block times across five attacks with recording active. The instrument has six voices. Extra generated notes still leave over MIDI and can steal a voice locally.

| Input keys | Generated attacks | Block time, µs | Late attacks |
|---|---:|---:|---:|
| C4, D4 | 6 | 1,103–1,113 | 0/5 |
| C4, E4, G4 | 6 | 1,203–1,204 | 0/5 |
| C4, D4, F4 | 8 | 1,274 | 0/5 |
| C4, D4, F4, A♭4 | 10 | 1,436–1,437 | 5/5 |
| Ten keys spaced ten semitones apart | 30 | 2,694 | 5/5 |

All bursts returned the expected notes and releases. Ten simultaneous input keys caused an audio underrun in each trial. Keep some margin for other processing. These examples give observed costs for specific chords, with no universal limit on the number of keys.

### Repeat on the assigned bench

```sh
tools/boards.sh --ram                 # build and inspect only
pico/usb/harmony-ram.sh --bursts      # hardware, five takes and a separate overload test
```

This hardware procedure requires the original single-Pico setup, an exclusive assignment and closed audio and MIDI clients. The [current bench](../../environment/BENCH.md#earlier-test-scripts) has different identities and port assignments. The [runner](../pico/usb/harmony-ram.sh) needs ALSA utilities, patch, OpenOCD and the lab probe. It checks the board, loads SRAM, runs the [score](../pico/usb/harmony_bench.py) and resets back into flash. WAV files and JSON counters land in `build-harmony/recordings/`. A deadline miss in the main score fails the test. The optional burst test reports overload separately. If interrupted, run `python3 build-harmony/host/deploy.py --ram --reset` or power cycle the target.
