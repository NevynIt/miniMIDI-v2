# Six voices on the RP2040 · initial prototype

For the current assembler, mixed DSP rack and USB measurements, see [Prism](prism.md). This page records the earlier isolated experiment.

**One DSP core played 36 oscillators at 48 kHz.** The fastest useful change was to resolve the three-instruction FM patch once at load time. With that prototype, the slowest block in a minute took 1,073 µs of the available 1,333⅓ µs. The ordinary interpreter missed deadlines at three voices even with a compiled oscillator bank.

[Reproduce the comparison](../tests/fm/README.md) · [Register layout decision](adr/0021-native-register-groups.md) · [Lookup precision and cycles](lookup-precision.md)

## Two one-minute performances

RP2040 B2 at 125 MHz, code and data in SRAM. Core 0 handled USB. Core 1 rendered all voices in order. The USB lab streamed four channels in each direction at 48 kHz, with 64 frames per block. Six MIDI ports controlled six independent voices. The score introduced each note separately, played chords and moved CC74 while notes sustained.

| Audio path | Events | DSP average | Slowest block | Missed deadlines |
|---|---:|---:|---:|---:|
| Direct C++, routings 5, 1 and 32 | 480 | 59.59% | 1,054 µs | 0 / 45,172 |
| Loaded FM5 patch, resolved once | 451 | 66.11% | 1,073 µs | 0 / 45,172 |

Both runs reported zero audio underruns, overruns, dropped events and late packets. In the first recording all 180 expected note frequencies were present, the two synth channels matched, the dry 440 Hz signal returned on channel 3, and channel 4 stayed silent. The mix peaked at 19,324 on a signed 16-bit scale and returned to silence. The two performances have different routing changes, so their average loads are not directly comparable.

## What the loader saved

The experimental extension loads one compiled program for six VMs. Each has a separate register bank. The assembler resolves `bell` to R8. Its 21 words hold six triples of phase, increment and level, plus feedback gain and two history words. The group occupies 84 bytes per voice. That figure excludes VM storage and the test harness.

```asm
sample:
  native fm5, x, bell
  write 0, x
  ret
```

For this exact program the loader checks the instruction pattern, entry point, group, output and work limit once. It binds the function and base, then the mixer calls the function in voice order for each sample. The general path dispatches the same three instructions for every voice and sample. Both paths use the same compiled FM routine and external block-rate controls.

| Two-second USB tests | One voice | Two voices | Three voices | Six voices |
|---|---:|---:|---:|---:|
| Interpreter with FM native | 543 µs | 1,046 µs | 1,550 µs · 967 misses | — |
| Resolved FM5 | 215 µs | — | — | 1,072 µs |

Times are maximum block durations. The two one-voice recordings matched sample for sample for 48,000 frames aligned at the first nonzero sample. These tests establish a useful special case. Programs with additional instructions, shared writes, control flow or debugger hooks need their own execution path and tests. The isolated prototype in the original archive used raw integer fields. Current builds use typed groups in Studio and the USB rack. Reassemble source for the new layout.

## How much precision fits

Eight independent builds of the direct engine ran the same four-second, 21-event test. All kept 32-bit phase. Each cell gives the slowest full block in microseconds.

| Weight | Repeated endpoint, truncate | Repeated endpoint, round | Stored deltas, truncate | Stored deltas, round |
|---|---:|---:|---:|---:|
| 15 bits · all passed | 1,110 | 1,165 | 1,027 | 1,051 |
| 24 bits · all missed | 1,804 | 1,901 | 1,686 | 1,778 |

**Use 32-bit phase, 15-bit weights and rounding for this instrument.** The rounded packed sine saved 114 µs compared with the repeated endpoint, at a cost of 510 extra bytes shared by all voices. Rounding added 24 µs in the packed build. Keep all three settings selectable at compile time. Check that every delta fits a signed 16-bit word before choosing this format for another waveform. Flash, PSRAM, TDM and RP2350 execution remain unmeasured.

## Did compilation change the sound?

The [generator](../tests/fm/generate.py) produces ordinary assembly and the C++ field layout from the same register declarations. These three [FM routings](https://github.com/google/music-synthesizer-for-android/blob/master/app/src/main/jni/fm_core.cc#L29-L75) use our own tuning, feedback scaling and envelopes. They exercise DX7 operator connections without attempting to emulate an entire DX7.

For the comparison with the existing INTERP instruction, both versions used 24-bit weights and truncation. Host C++ and Chromium/WASM matched across 65,536 samples per routing. On the Pico, all samples and persistent state at block boundaries matched for 24 blocks per routing. The table gives average time per 64 samples for one voice without USB.

| Routing | Full assembly | Direct C++ | Speedup |
|---|---:|---:|---:|
| 5 | 5,172.58 µs | 227.79 µs | 22.7× |
| 1 | 5,258.58 µs | 216.00 µs | 24.3× |
| 32 | 4,914.50 µs | 239.17 µs | 20.5× |

The separate three-instruction version also matched direct C++ at each tested setting. For rounded 15-bit FM5, it averaged 489.67 µs versus 105.88 µs directly. The live results above include the remaining USB engine work. The original USB firmware stayed in flash throughout. After reboot, descriptor checks, all six MIDI ports, duplex audio and return to silence passed.
