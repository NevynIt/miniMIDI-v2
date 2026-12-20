# Soft Keys · R64

[Play Soft Keys](https://ai.dweomyr.it/minimidi/dsp-vm/starter.html) · [Hardware replay and R55 handoff](HANDOFF.md) · [Original Duo](../examples/duo.rack)

**Start with eight native voices sharing the FM sine, at 1/16 gain per voice.** Eight simultaneous full-velocity A4s leave 6.06 dB of digital headroom. It needs no card or external memory. Eight is the workload to try on a board. This offline experiment sets no physical polyphony limit.

Tap **Two players → Listen** for overlapping D4s and independent sustain. Try **8 × A4** with **Duo ×8 · original gain**, then **Soft Keys**. Switch off **Fit** for the same vertical scale. The downloaded WAV preserves the exact digital render.

## The sound

| At velocity 127 | Voices heard | Eight-note D minor chord peak | Eight A4s peak | Samples clipped on A4s |
|---|---:|---:|---:|---:|
| Original Duo, gain 0.2 | 2 | 12,311 | 13,048 | 0 |
| Duo expanded to eight, gain 0.2 | 8 | 33,826 | 52,192 | 1,256 |
| Duo expanded to eight, gain 1/16 | 8 | 10,569 | 16,304 | 0 |
| Soft Keys, gain 1/16 | 8 | 10,571 | 16,312 | 0 |

Peaks are absolute PCM units in the wide mono sum before saturation. The unmodified instrument steals down to two voices. Increasing polyphony alone also clipped 15 samples in the D minor chord. The gain change protects the dry mix. The rest of the desk can add gain or other instruments.

Duo’s attack takes 960 frames, decay 2,880, sustain 19,661 in Q15. Its 200 ms release setting rounds to 9,601 frames at 48 kHz. A key lifted during attack releases from its current level. The [native ramp](starter.hpp) carries integer remainders between frames. With the original oscillator, its samples equal the VM’s in all seven scores at both matched settings. The native starter fixes these defaults. Duo retains editable CC73, 75, 70 and 72.

[Seven scores](results/events.csv) × [nine variants](results/render.csv) cover velocity, independent sustain by source, maximum chords, unison, steals, a 233-frame tap and a held A4. Results agree across 17, 32, 48 and 64-frame windows, including non-aligned attacks. Native and WASM hashes match for all 63 runs. The two main paths also match on every sample.

## What one firmware costs

Both boards use the full [R08 Studio](../../usb-descriptors/studio/engine.cpp) at `68a258cb8d291e708386e02ea72895a77140dd26`. Each link keeps existing instruments, USB, mixer, Lua, sequencer and routing. Each variant changes the cold-start selection in a disposable copy. The host [integration check](probe.inc) starts silent, plays two ports through the stereo desk, checks release and Panic, restores the regular factory bank and runs Studio’s regression suite.

[Link maps summarized in bytes](results/arm.csv). Parentheses show the increase over each board’s stock Studio. Flash includes the initial image of SRAM code and data. Static SRAM spans the vector table through BSS and alignment. Heap and stack usage are separate.

| Build | RP2350 flash | RP2350 static SRAM | RP2040 flash | RP2040 static SRAM |
|---|---:|---:|---:|---:|
| Stock Studio | 1,441,864 | 179,516 | 1,455,140 | 183,824 |
| Duo · 2 VM | 1,442,760 (+896) | 179,532 (+16) | 1,456,036 (+896) | 183,840 (+16) |
| Native · resident Duo sine | 1,445,192 (+3,328) | 183,256 (+3,740) | 1,458,620 (+3,480) | 187,692 (+3,868) |
| Native · extra 256 samples | 1,445,728 (+3,864) | 183,792 (+4,276) | 1,459,164 (+4,024) | 188,236 (+4,412) |
| **Soft Keys · resident FM sine** | **1,445,208 (+3,344)** | **183,272 (+3,756)** | **1,458,636 (+3,496)** | **187,708 (+3,884)** |

**Why the shared FM table?** Studio already has a 2,048-byte midpoint sine for NEXT, a 1,024-byte FM table and a 512-byte pitch table in SRAM. Each stays single in the link maps. The compact alternative adds 512 bytes and calculates the slope from two samples. Reuse saves 520 bytes on RP2350 and 528 on RP2040, including code and alignment. The original oscillator costs 16 bytes less than FM reuse in either native build. Its direct lookup has 41.05 Q15 steps of RMS error against an ideal sine, versus 1.35 for both interpolated versions.

The two 256-point versions use the same 90% amplitude, 32-bit phase, 15-bit rounded interpolation weight and compensated gain. Their results matched over [1,048,576 positions](results/wave.csv) and in [Studio’s stereo mix](results/studio.txt). The separate USB diagnostic tone is generated at lower amplitude for a different purpose. A reduced firmware omitting FM should reconsider the compact table.

### Voice and shared RAM

- **Native** uses [32 bytes per slot](results/objects.csv) plus 268 bytes shared for presses, sustain and counters. All 524 bytes are already included in the static SRAM figures. Zero heap requests during rendering.
- **Duo** embeds a 752-byte DVR1 package in flash and reuses Studio’s existing 2,376-byte Rack. Estimated additional Arm heap payload is 8,979 shared + 1,680 per voice, or **12,339 bytes for two**. Each slot contains a 1,456-byte VM, 56-byte part, 40-byte voice and 128-byte output buffer. The shared estimate uses target object sizes and host-observed capacities for the program, labels, bank, controls and notes. See [maps.py](maps.py). On the 64-bit host the [allocation counter](results/heap.csv) measured 15,203 live bytes, 16,190 peak loading and no playback allocation. Target allocator overhead, fragmentation, stack and heap peaks remain unmeasured.

## Timing on the desktop

Microseconds per block on AMD Ryzen AI Max+ 395, GCC 12.2, `-O3`. Nine repetitions of the eight-note chord including release and final silence. Timing covers event application, rendering, mixing and PCM saturation. It excludes setup, I/O, score window construction and hashing. Medians and p99 include timer overhead. Maxima include host scheduling.

| Eight voices at gentle gain | 32 median | 32 p99 | 32 maximum | 64 median |
|---|---:|---:|---:|---:|
| Duo ×8 VM | 7.84 | 10.25 | 31.79 | 15.65 |
| Native with Duo’s oscillator | 0.47 | 0.79 | 3.47 | 0.75 |
| Native compact | 0.66 | 0.96 | 4.84 | 1.11 |
| Soft Keys | 0.56 | 1.00 | 4.78 | 1.05 |

At original gain and two voices, the pedal phrase took 2.01 µs median in Duo and 0.16 µs using the native FM sine, per 32 frames. [Full timing in ns](results/host.csv). The native path also changes scheduling and ADSR arithmetic. The table alone accounts for only part of the difference. [R16](../r16/README.md) measured other instruments on silicon and motivated internal SRAM placement. These new times are host-only. Neither board, SD, PSRAM nor physical audio was used.

## Reproduce

From `labs/dsp-vm` with C++20, CMake, Ninja, Python 3, Emscripten 3.1.64 and Node 22. For the firmware links use Arm GCC 12.2.1, Pico SDK 2.1.1 at `bddd20f928ce76142793bef434d4f75f4af6e433` and the local R08 commit. M0+ uses Thumb, M33 uses Armv8-M Main with DSP and softfp. The DSP hot sources use `-O3` and MIDI bookkeeping uses GCC `-Os`. Labels in the results files are documented by [reference.hpp](reference.hpp).

```sh
bash r64/check.sh             # native, ASan/UBSan, WASM, digital references
bash r64/check.sh --arm       # also link 10 ELFs and run the Studio tests
bash tools/web.sh             # complete live lab build
node tests/demos.cjs http://localhost:8101/
```

The check generates raw mono streams, the fresh measurements and optional maps in `build-r64/`. It verifies deterministic results and leaves new host timings separate. Neither command deploys firmware.
