# Trace a sound across patches

Design record for the [DSP lab](../SCOPE.md). Baseline observations predate [Studio](studio.md). The numbered connections and loading steps below describe the rack prototype. The [target design](adr/0019-link-named-buffers-at-installation.md) links shared names during installation and [packs registers](adr/0020-pack-registers-at-assembly.md) during assembly.

```text
Modulator  →  shared buffer  →  voice  →  audible click
   STORE         cell 37       read         frame n
     ↑___________________________|
       Find the write it read
```

## Scope review

| Lens | What matters |
|---|---|
| Professional practice | Explain causality. For a wrong sample, identify the value consumed, the write that supplied it and the exact instruction or external event responsible. Include writes that leave the same value. |
| Raw evidence | Start with the compiled programs and line maps, initial register words and buffer contents, exact input samples, block boundaries, applied MIDI and lifecycle events, and actual execution order. |
| Methods | Inject one impulse and a known modulation ramp. Compare an uninterrupted render with a stepped render and a replay using the C++ tests and the same WASM engine. Exercise the timeline in Playwright. |
| Independent checks | Predict the first affected sample by hand. Compare against a simple reference calculation, then verify the same-build output and state at selected stops, including after a backward seek. Measure memory, seek latency and impact on live processing. |

## Baseline

With Float32 at 48 kHz, a 128-frame block on a fresh instance with attack gave these results using the existing WASM engine.

| Example | Instructions executed | VM work units | Bytes in starting snapshot |
|---|---:|---:|---:|
| [Tape echo](../examples/echo.dsp) | 2,050 | 2,050 | 38,677 |
| [Stereo low-pass](../examples/lowpass.dsp) | 6 | 1,878 | 277 |

One BIQUAD processed all 128 frames. Copying Tape echo’s starting snapshot at every instruction would cost about 75.6 MiB for this single block. That estimate excludes the extra state needed to resume inside a call. Today’s [snapshots](../src/vm.cpp) are for block boundaries.

The current [register bank](adr/0007-patch-register-bank.md) belongs to one running patch. The existing [debugger](adr/0005-state-and-replay.md) replays a copy of one block while audio continues. The current bench runs a single patch.

### Why live recovery matters

The [worklet](../web/worklet.js) currently latches fallback until a new load. The [native VM](../src/vm.cpp) can begin another block with state mutated before the fault. Replacing the output alone leaves those mutations intact.

In the existing Float32 WASM engine at 48 kHz, a four-frame test wrote 0.75 to a one-cell buffer, incremented the cursor and read past the end at PC 4. The dry output was 0.25. A corrected reader loaded with Keep state read 0.75 and retained cursor 1. A clean reload read zero with cursor 0. For a complex patch, recovery must account for shared writes as well as local registers.

### What five seconds of history can cost

The Float32 WASM engine under Node rendered Tape echo at 48 kHz with 1,875 blocks of 128 frames. Each block had a mono impulse of 0.5 at the block number modulo 128. The first block received an attack. Each starting state occupied 38,677 bytes. The table counts only the saved state bytes and mono Float32 input samples.

| Save state every | States plus input | Blocks to render to reach a selected block's end |
|---|---:|---:|
| 1 block | 70.08 MiB | 1 |
| 16 blocks | 5.27 MiB | 1–16 |
| 64 blocks | 2.02 MiB | 1–64 |

Restoring the last retained state and replaying to the end reproduced the final stereo block exactly for each interval. This check covers one patch and one seek point. The totals exclude watches, edits, events, output, object overhead and VM memory. Measure seek time and total memory across multiple patches before choosing defaults.

## Agreed scope

- [One core and one clock](adr/0010-single-core-patch-execution.md) per microcontroller. Run patches together in author-defined order. A modulation write is visible to a later reader in the same cycle. TDM buffering is a separate experiment.
- Keep each instance's registers and scratch buffers private. Assemble shared names to global buffer numbers. Permit multiple writers, including accumulation, replacement and in-place processing. Flag likely mistakes only at compile time or on the host. Pico builds contain no overwrite warnings.
- Step or run N instructions, DSP cycles or audio blocks. One cycle advances one audio frame across the running patches. VM work and hardware clock counts are separate measurements. Bulk instructions are atomic. Show before and after values with changed cells highlighted.
- [Capture](adr/0012-pause-and-capture.md) leaves processing and audio running. In Debug, a breakpoint or Pause freezes every patch. Audio stays silent while paused or stepping. [Live steps and replay](../SCOPE.md#inside-an-instrument) differ in how they handle external actions. Drop new microphone samples during pause. In the extended debugger, inspecting a recording leaves the live resume point untouched.
- Inspect all registers and shared state at a common execution point. Record selected registers and buffer regions. In a recorded trace, rewind, edit a register or writable buffer and resume on a [trace branch](adr/0011-host-trace-branches.md) while preserving the original run. [Back is restricted to recordings](adr/0029-keep-back-in-recorded-traces.md). In a mixed trace, [select an emitted MIDI event](../SCOPE.md#follow-a-note-back-to-its-instruction) to inspect its generating instruction.
- Full debugging and recording target PC and WASM. Browser-only features include conditional breakpoints, register and buffer watchpoints, and jumping back to the last writer. Distinguish a write from a change, including writes that store an identical value. The Pico execution path must remain usable with tracing omitted.
- Shared cells start at zero and persist until overwritten or cleared. Run block once, sample for each frame and postblock once, in patch order within each phase.
- Instruction breakpoints stop before execution. Watchpoints stop after the responsible instruction. Both interrupt Run N. A partially completed cycle counts as the first cycle when stepping or running by cycles. Replay pauses at the end of recorded input.
- When armed, retain a rolling trace window bounded by duration and memory, including the lead-up to a stop. A single cursor connects audio, register and buffer lanes to the complete machine state down to individual instructions.
- Compare original and edited runs using the same recorded inputs, MIDI and controls. Bound both the count of histories and their combined memory. Target up to four total when affordable, preserving the original. Measure how many fit, the cost of switching and the work of comparing two runs.
- A human-readable manifest and corresponding visual view describe a complex patch. Compile it as one self-contained package. Select one or several packages from a library. Instances run in declaration order. Show each instance's controls together. A CC reaches every matching binding.
- [Shared addresses are global](adr/0014-global-buffer-numbers.md) across the active set. Two packages using B3[0] are linked, even if the authors chose different names. Do not silently relocate them or reject them merely for overlapping. Keep private scratch storage separate.
- Persistent buffers retain values until changed. Streaming buffers advance with audio time. Expose both through the same DSP instructions. Physical and browser endpoints consume and supply tracks through the wiring, without requiring a final output patch. See [the original buffer designs](original-buffers.md).
- [Live fault containment](adr/0013-live-fault-recovery.md) must behave the same in the browser and on Pico. Freeze the whole machine on faults in Debug only. In Live, disable only the VM instance that suffered a fatal fault. Keep the engine and other instances running without an automatic retry loop. A bad shared value may affect any reader. Do not promise to recover a faulty algorithm.
- In the rack prototype, the [standard allocator](adr/0015-instrument-voices.md) assigns routed notes to voices and publishes their controls at predefined shared addresses. Each voice has its own instance of the instrument's patch, possibly a complex patch. The [extended design](adr/0027-let-instruments-interpret-their-inputs.md) makes allocation optional.
- Save reusable source patches, a complete editable composition, a portable compiled composition and a debug session with optional trace and A/B edits.

## Loading and activation

The [old package notes](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/todo.md#L77-L124) discuss compiling and linking named objects. The [SD code](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_SD.cpp#L399-L425) provides file I/O. The current [DVM1 serializer](../src/program.cpp#L550-L648) represents one program. The [Pico probe](../tools/pico.sh) embeds its bytes at build time.

1. Compile a complex patch into one portable package with an ordered instance list, programs, buffer declarations, controls and endpoint bindings. Reference data by ID and offset. Check numeric profile and phase width.
2. Select one or more packages from a library. The [SD store](../../../firmware/modules/sd_store/README.md) would supply bytes to a [loader](../../../firmware/modules/patch_loader/README.md). Simulate this in the bench with ordinary files. Check format, bounds and available resources. Preserve explicit global operands.
3. Switch at a block boundary. Report a failed activation. The browser keeps the [draft separate from the active program](adr/0003-live-program-changes.md). Pico need not keep a second complete configuration, guarantee an uninterrupted switch or undo an author's mistake. Run a loaded, self-contained selection from owned memory.
4. Persisting a boot selection is separate from loading or activation. The [v2 persistence proposal](../../../docs/firmware-research/04-programmable-patches.md#apply-save-and-recovery) describes durable storage and recovery beyond this lab.

## From a key to six voices

The [shared voice event proposal](../../../docs/firmware-research/10-voice-events.md) covers the Patchbay, sequencer, instruments and DSP. The original wave code supplied envelopes and lifecycle hooks. Wiring routed notes into that path is new work. Studio plays notes from connected MIDI devices through the selected input ports and channels. The original single-patch [browser input](../web/app.js) handles CC, the [VM](../src/vm.cpp) has attack, release and stop hooks and [Twin pluck](../examples/pluck.dsp) tunes from a frequency parameter.

```text
             Pad · 6 voices · one complex patch
Note On E4 → allocate voice 2 → B3[6..8] → envelope → oscillator
                                               ↓          ↓
                                         modulation     mixer
```

The example uses zero-based voice numbers and three cells per voice. Two instruments can receive the same notes yet choose different voices. Two patches can also follow one voice by reading its addresses directly. Trace the event delivered by the Patchbay, voice assignment, cell writes and each reader with the voice and part identified. A seek must restore the allocator, held notes and pedal state as well as VM state.

### Agreed behavior and tests

- Write note, velocity and gate before invoking each corresponding attack or release hook in event order. An Off and On for the same key can leave the cells unchanged while restarting an envelope. Test identical velocity, two events at one frame, pedal-held notes and two devices playing the same key with independent releases. Check normalized note and velocity in all four [numeric profiles](../include/dsp/numeric.hpp). Raw Hz exceeds the fixed-point signal range.
- Use [one patch runtime for synthesis](adr/0016-synthesis-in-patches.md). Let a patch combine optional compiled generators and scripted code through the same registers and buffers. Share immutable program data when possible. Keep per-voice phase, envelope and filter state explicit and traceable. Validate the required compiled operators at activation. See the [original timings](original-synth-bench.md) and [matched test](voice-bench.md).
- Make allocation configurable. By default, use a free voice first, then the voice that began releasing earliest, then the oldest held voice. A stale release must never kill the new note. Let a voice declare when it has finished its tail and can stop. A zero output sample alone says nothing about pending audio or shared modulation. Allow continuous operation where required.
- Test a fatal fault during a note. Allow the disabled VM to start fresh only on a new assignment to that voice, leaving other voices and shared state intact. No re-entry on the failed note. A non-voice VM stays disabled until explicitly reloaded.

## Spectrum and parameter controls

Use a logarithmic frequency axis in both live and stopped spectrum views. Keep level in dB. Give each octave equal space. The [original display](../web/audio.js) already plots dB vertically but spaces frequencies linearly. At 48 kHz the [1,024-sample analysis window](../web/app.js) spaces bins 46.875 Hz apart. Changing the axis alone cannot resolve the bass. Test a longer window in both views, use the actual sample rate, label frequencies, keep DC separate and preserve narrow peaks. Test known tones, silence and overlapping input and output spectra.

The [headless parameter design](adr/0004-headless-parameters.md) applies to curves too. The portable DSP owns the conversion from control positions to useful values. The browser displays the result. A physical control must be able to reproduce the same movement.

### Agreed controls

- Send the same raw 0–127 values from a CC-bound slider and a MIDI controller. Preserve the CC number and its value separately. Show the effective value in units next to the raw position. A separate fine control can edit a single parameter at engine precision. Do not silently round a saved preset to seven bits when displaying it.
- Let a patch opt into a custom lookup table or a logarithmic curve over positive endpoints, for example pitch, cutoff or decay time. Keep linear as the default. Resolve curves in the shared DSP when a control changes, outside the per-sample loop. Expose both the input and derived values for tracing. Keep old ratio-based patches and MULCARRY semantics intact.
- In [Twin pluck](../examples/pluck.dsp), offer a 50 ms to 10 s decay control. Define decay here as the time for the amplitude envelope to fall by 60 dB from its initial value, with no intervening release. This definition applies to this exponential envelope. Other patch authors can still choose their own envelopes.
- Verify every CC position across live playback, preview, offline rendering and replay. Check shared bindings, saved defaults, reloading the compiled package and changing sample rate. Values between CC positions should survive a round trip through the fine control.

### Why use a time parameter

A native probe at 48 kHz ran the existing Twin pluck attack, stepped the [VM](../src/vm.cpp) and watched R15 fall to 0.001 of its initial value. CC71 originally wrote the multiplier directly to R13.

| Control | Float32 | Fixed16 |
|---|---:|---:|
| Current default 0.9998 | 719.6 ms | 674.9 ms |
| Requested 0.99998 | 7.19 s | 4.72 s |
| CC71 value 126 | 18.2 ms | 18.3 ms |
| CC71 value 127 | Holds at unity | 4.72 s |

For CC value `v`, try `seconds = 0.05 × 200^(v/127)`. The ideal per-sample multiplier is `g = 0.001^(1/(seconds × sampleRate))`. The current [Fixed16 encoding](../include/dsp/numeric.hpp) rounds those 128 multipliers to just 57 distinct values at 48 kHz. Carrying discarded bits in MULCARRY helps the multiplication but cannot recover a rounded coefficient.

In a standalone integer model, storing the small loss `1 − g` instead preserved all 128 steps. At 48 kHz use `loss = round((1 − g) × 2^24)`. For each nonnegative Fixed16 envelope sample, accumulate `level × loss` in a 32-bit unsigned word, subtract the high bits above the 24 fractional bits from the level and retain the low 24 as the next remainder. Start with zero remainder. Preparation can select the greatest fractional width that keeps the largest loss in 16 bits for the chosen range and rate.

Starting at 0.85, all 128 measured decay times increased strictly at each of 8, 44.1, 48, 96, 192 and 384 kHz. Maximum relative error against target time was below 0.4% for these cases. This is a feasibility check for a positive exponential envelope, separate from the current VM and from hardware timing. The implemented DECAY operator and measured results are in [Studio](studio.md).

## Original implementation prompt

Extend the portable C++ DSP VM and its browser workbench so I can trace a sound through multiple running patches sharing buffers. Demonstrate a modulator controlling a voice. Let me follow a surprising sample back to the instruction that supplied its value, even across a block boundary.

Let me set breakpoints, step or run a count of instructions, frames or blocks, inspect every register at a stop and record selected registers and buffer regions. Let me scrub backward and forward with the code, bytes, values and audio position in sync. Preserve the original input and applied controls for replay. Let me edit state in the past, resume and compare the two runs.

Show the spectrum on a logarithmic frequency axis in Live and Preview. Make Twin pluck decay playable from a real MIDI knob and let me trace the same control conversion from the bench.

Play a six-voice instrument. Follow one note through its assigned shared cells into a complex patch and compare a retrigger with a sustained note. Show two separately compiled packages exchanging values through B3 without a remap. Test persistent feedback alongside a rotating audio track. Inject a bad index and a runaway loop. Verify that unrelated patches still run, that shared values remain observable and that Live follows the same portable failure path on browser and native builds. Verify Pico builds separately and report the limits of any hardware testing.

Prototype choices that can be tested, including execution scheduling and trace storage. Compare alternatives on the same captured runs, measure timing and memory with tracing on and off, and recommend the option supported by the evidence. Keep Pico constraints visible. Bring product semantics and preferences to me for a decision.
