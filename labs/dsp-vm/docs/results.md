# Verification notes

[Prism](prism.md) covers the current six-operator VM, additional compiled effects and the USB bench. The RP2350 results are build checks only.

[Studio verification and updated board probes](studio.md) cover the extension to 49 instructions. The older data below describes the single-patch baseline.

## Signal checks

- GCC 12.2 release builds passed the native suite in all four profiles with 32-bit phase. All 44 opcodes executed. Tests include nested calls, bad branches, bounded loops, indirect addressing, input ownership, lifecycle, block-size changes, stereo histories, a feedback impulse, program transfer and replay.
- Float32 with 32-bit phase and Fixed16 with 16-bit phase also passed under AddressSanitizer and UndefinedBehaviorSanitizer. Each run tried all truncations of a sample binary and 2,000 deterministic changes, first checking checksum rejection and then recomputing the checksum to exercise the loader.
- Emscripten 3.1.64 and Node 22 exchanged programs in both directions. For nine two-second renders per profile, the worst difference between raw WASM float output scaled by 32,767 and the native PCM16 file was **0.501 counts**. The tolerance was 1.01 to allow PCM rounding. The tenth example hit its intended execution limit in each build.
- Chromium with Playwright exercised the AudioWorklet, non-silent stereo recording, WAV loop, synthetic microphone selection, simulated CC, invalid edits during playback, live breakpoints, exact replay, testing an edit against a frozen block, file import, session restoration, fault recovery, numeric profiles and a narrow viewport. Physical MIDI, acoustic loopback, audible quality, end-to-end latency and browser underruns remain unmeasured.

## Numerical findings

A 32-bit phase accumulator substantially reduced the pitch error in the original [440 Hz experiment](adr/0009-build-time-arithmetic.md). Keep phase at 32 bits for the supplied builds. In a separate Fixed16 render, rounding each decay multiplication left an audible tail. The peak over the final 50 ms of Twin pluck was 572 PCM16 counts before carrying the low product bits and zero afterwards. The carry is an explicit register. The test checks the tail without relying on a final stop event.

The Float64 build is a reference for arithmetic comparisons. It still uses the selected phase width and a 1,024-entry sine table. The comparison player runs the same source with float audio I/O and PCM16 audition files. It cannot establish an ideal mathematical waveform.

## Dispatch and cost

**Prefer block operations for uniform buffer work.** On this x86-64 Ryzen AI Max+ 395 host the block gain ran faster than the equivalent four-instruction per-sample loop in all profiles. Use sample instructions for evolving indices, feedback and explicit timing.

The [benchmark](../src/bench.cpp) times one mono 128-frame gain at 48 kHz, including planar float conversion. The direct loop is the reference. Values are median microseconds per block with the range of seven run means in parentheses. One warm-up and seven measured rounds rotated the order with 6,000 blocks per path per round. Each sample was checked on every iteration. There were zero mismatches and zero observed times over 2.667 ms. The timer contributes significantly to the shortest direct-loop times.

| Build | Sample VM | Block VM | Direct loop |
|---|---:|---:|---:|
| Float32 | 2.310 (2.268–2.361) | 0.397 (0.388–0.469) | 0.035 (0.034–0.036) |
| Fixed16 | 1.973 (1.811–2.583) | 0.517 (0.501–0.728) | 0.297 (0.291–0.421) |
| Fixed32 | 1.789 (1.784–1.833) | 0.484 (0.479–0.488) | 0.252 (0.251–0.268) |
| Float64 | 1.564 (1.551–1.578) | 0.355 (0.350–0.358) | 0.025 (0.024–0.026) |

A separate instrumented gprof run pointed to VM step dispatch as the main cost. The sample version dispatches 512 times per block, the bulk version three times. The desktop had 32 logical processors and a one-minute load average of 0.60 at measurement start. No claim about relative MCU speed follows from these host numbers.

The [whole CLI check](../tools/render_check.py) includes startup, assembly, two seconds of stereo Twin pluck rendering and file writing. It verifies frame count, spectral peaks and decay. Seven interleaved runs after warm-up gave median milliseconds per file of 10.62 (7.40–11.94) for Float32, 10.62 (7.78–11.21) for Fixed16, 10.32 (9.33–11.19) for Fixed32 and 10.73 (8.62–11.59) for Float64. The ranges overlap. The profile ranking is inconclusive.

## Embedded limits

Both compile-only Pico SDK probes linked using Arm GCC 12.2. The size tool reported 79,672 text bytes for Pico Fixed16 and 76,148 for Pico 2 Arm Float32. The probes include the loader, pluck image, runtime and SDK. Stack and dynamic allocation require separate accounting. The probes request a 32 KiB stack and have not been run on boards.

Prepare the program off the render path. Budget the program, register bank, 256 sample slots per active I/O channel, declared buffers, table initializers, allocator overhead and any simultaneous replacement. The 9,600-sample echo history alone needs 19,200 bytes in Fixed16 or 38,400 in Float32. The lab maximum can exceed a board’s available RAM. A firmware integration needs a target-specific memory check before allocation.

In the browser, snapshots copy mutable history per block, live replacement prepares the image in the worklet message handler, and recording posts stereo chunks. These can cost time under load. Debug captures cover one block. The workbench monitors two outputs and duplicates a mono channel. The VM exposes the full declared layout. No USB/TDM timing, flash persistence, physical device integration or hard real-time guarantee is implied.
