# Fixed16 lookup precision

On the tested sine, the current VM and the intended 256-point value-and-delta lookup produced identical samples. Both form one wide product and discard fractional bits once. Computing two separately truncated products loses more precision. Storing a difference that already equals the subtraction of two quantised endpoints can save arithmetic, but adds no precision by itself.

## Where the tables came from

- Jill’s [generator](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/genTables.py#L24-L58) credits John D. Haughton’s picoX7 tooling. Its active Python code writes 1,024 samples per waveform. The commented DX7 examples correspond to [picoX7’s generator](https://github.com/SloeComputers/picoX7/blob/39e6b5d68a0a7fa364d3d5b94330636c6465c3b7/Source/DX7/AUTO.py#L52-L109). The [lab generator](../tools/table.py) feeds a [constant C++ sine table](../include/dsp/numeric.hpp). The built-in sine uses direct indexing. The comparison below exercises the separate INTERP instruction.
- The [DX7 log-sine ROM](https://www.righto.com/2021/12/yamaha-dx7-reverse-engineering-part-iii.html) compresses discrete values using differences. Google’s synthesizer for Android provides a closer arithmetic comparison. It [computes the differences between stored samples](https://github.com/google/music-synthesizer-for-android/blob/master/app/src/main/jni/sin.cc#L44-L50) and [offers both lookup paths](https://github.com/google/music-synthesizer-for-android/blob/master/app/src/main/jni/sin.h#L31-L55). The miniMIDI credit identifies the generator. The provenance of its packed interpolation formula remains uncertain.

## One sine period

Host C++ test with the lab’s Fixed16 VM. Use a sine at 90% of full scale, sample each table at phase i/N and encode once as Q1.15. Feed [INTERP](../src/vm.cpp#L513-L526) all 65,536 evenly spaced phases. Repeat with the same positions on the 32-bit phase grid. Compare with the real sine, measured in units of one 16-bit sample step. The two phase builds gave the same results.

| Method | Table bytes | RMS error | Peak error |
|---|---:|---:|---:|
| 256 samples, two weighted products truncated separately | 512 | 1.5785 | 4.3211 |
| 256 samples, current INTERP | 512 | 1.3078 | 3.4430 |
| 256 sample/delta pairs, intended 8-bit fraction | 1,024 | 1.3078 | 3.4430 |
| 512 samples, current INTERP | 1,024 | 0.6741 | 1.8887 |
| 512 samples, experimental rounding to nearest | 1,024 | 0.4703 | 1.4268 |

These are table payload sizes and host accuracy measurements for one periodic function. Pico timing, flash access costs and other functions need separate measurements. A signed 16-bit delta cannot represent a jump from −32,768 to +32,767. The VM widens before subtracting.

## Regression cases for implementation

- The [legacy 256i handler](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/exec_asm.cpp#L1063-L1067) keeps ten bits with `0x3FF` for an eight-bit fraction. At phase `0x0180`, a base of 1,000 and a delta of 256 yield 1,384. The intended midpoint is 1,128. Derive each mask from the fraction width. The 64, 256, 1,024 and 4,096 point variants use 10, 8, 6 and 4 fractional bits respectively on a 16-bit phase grid.
- [Current INTERP](../src/vm.cpp#L513-L526) shifts the fraction right one bit before the multiply. For even lengths the dropped bit is zero. For a three-entry table `[-1, 1, 0]` at 16-bit phase 1, the VM yields −32,767. Using the full fraction and flooring the result gives −32,766. Preserve the full fraction when evaluating rounding policies.
- Test exact knots, negative slopes, the last-to-first interval and clamped mathematical endpoints separately. The [morph design](adr/0017-device-buffer-map.md) also needs tests for both ends of the bank and an intermediate blend.

## Timing stored deltas

A separate host experiment isolated a 256-point Fixed16 lookup with phase advancement and a checksum. The code used a fixed table length, warmed the tables and bypassed interpreter dispatch. Each entry is median nanoseconds per lookup across 13 timed passes of 4,194,304 samples, following three warmups. The test rotated the execution order. Each cell gives truncation and rounding times in that order. Lower is faster.

| Target and phase / fraction bits | Wrapped pair of samples · 512 B | Repeated endpoint · 514 B | Sample + delta · 1,024 B |
|---|---:|---:|---:|
| PC 16 / 8 | 0.781 / 0.712 | 0.586 / 0.634 | 0.511 / 0.527 |
| PC 32 / 24 | 0.675 / 0.733 | 0.626 / 0.781 | 1.000 / 1.026 |
| PC 32 / 15 | 0.657 / 0.781 | 0.624 / 0.781 | 0.490 / 0.510 |
| Chromium 16 / 8 | 0.834 / 0.858 | 0.691 / 0.739 | 0.548 / 0.644 |
| Chromium 32 / 24 | 0.763 / 0.834 | 0.739 / 0.787 | 0.644 / 0.691 |
| Chromium 32 / 15 | 0.787 / 0.834 | 0.739 / 0.811 | 0.596 / 0.691 |

The repeated endpoint stores one extra copy of sample zero, allowing the last interval to read the next cell directly. The packed case uses one 32-bit load. The lab machine ran GCC 12.2 on AMD Ryzen AI Max+ 395 and Emscripten 3.1.64 in Chromium 134, both at `-O3`. Both targets matched the reference over 65,536 test phases per configuration and produced the same checksum. These timings describe throughput for a small table in cache. They exclude the VM, voice scheduling and competing memory traffic.

### Keep pitch resolution independent

In the 32 / 15 experiment the accumulator retains every bit of its 32-bit phase. Only the interpolation weight is reduced to 15 bits. That keeps even the largest difference between two signed 16-bit samples within a signed 32-bit product, including the rounding increment. For this sine, rounded RMS error was 1.21212 steps with 24 fractional bits and 1.21215 with 15 across 1,048,576 positions. Steep edges may behave differently.

## Measured on RP2040

At 125 MHz with code and data in SRAM, each entry gives the median number of clock cycles per lookup rounded to the nearest cycle. Each pair shows truncation / rounding. A run performs 32,768 lookups with phase advancement and a checksum. The table shows 13 timed runs after three warmups. The short host run and hardware produced checksum `7923b7bc` with no mismatches between layouts.

| Phase / fraction bits | Wrapped · 512 B | Repeated endpoint · 514 B | Stored deltas · 1,024 B |
|---|---:|---:|---:|
| 16 / 8 | 25 / 26 | 23 / 24 | 22 / 23 |
| 32 / 24 | 56 / 63 | 55 / 62 | 52 / 57 |
| 32 / 15 | 23 / 27 | 22 / 26 | 18 / 24 |

Arm GCC 12.2 emitted a long multiply helper call for each 32 / 24 loop on RP2040. The 32 / 15 loops avoid it. With 32 / 15, rounding cost six cycles in the packed loop. The [live FM test](fm-pico.md) measured the impact on whole audio blocks. Table placement in flash or PSRAM is unmeasured. The Pico 2 image was cross-compiled only.
