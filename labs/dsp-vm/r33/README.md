# R33 · How many FM voices fit on one RP2350?

**Start at 30 voices on one 150 MHz M33.** The hardest 32-frame job took 551 µs. That leaves about 116 µs of the 666.67 µs budget for integration. At 36 voices only 5 µs remained. This is a starting point for this patch with transport still to test.

[USB recovery and handback](RECOVERY.md) · [23 physical takes](results/bench.csv) · [Per-block timings](results/timing.bin.gz) · [RP2040 comparison](../spread/README.md)

## Play the same chord

At 120 MHz, the 18-voice score took **625 → 422 µs** at its peak, a 32% reduction. The synth part alone peaked at **528 → 356 µs**. Output matched down to the last sample. The RP2040 drove real TDM and DMA. The RP2350 ran the same single-board job against a timer and SRAM rings, with USB serial active. The difference includes both the chip and its surroundings.

| One core, Fixed16 | Highest tested with every job in budget | Completed by using the lead | First tested overrun |
|---|---:|---:|---:|
| RP2040 · 120 MHz, R22 | 18 voices · 625 µs | None seen | 21 voices · 171 late |
| RP2350 · 120 MHz | 27 voices · 621 µs | 30 voices · 689 µs | 33 voices · 94 late |
| RP2350 · 150 MHz | 36 voices · 662 µs | 39 voices · 718 µs | 42 voices · 84 late |

We stepped in threes because the score has three equal voice groups. On the M33 we repeated each boundary twice with the installed image. These are observed limits for a 2.2 s phrase. The R22 three-board result of 48 voices is a different configuration.

**The release is the expensive moment.** The chord starts rendering at slot 1,100. Slot 1,547 prepares the mass release for 1,550 while still rendering all the voices. At 150 MHz with 36 voices, the attack cost 616 µs and the release job cost 662 µs. At 39 voices, only slots 1,347, 1,417 and 1,547 exceeded budget. The maximum backlog was 52 µs and every publication made its target. At 42 voices, all 97 jobs from the attack until the stop exceeded budget. The ring filled before the release.

| Overload case | Jobs computed | Jobs over 666 µs | Late publications | Peak work | Peak work + backlog |
|---|---:|---:|---:|---:|---:|
| RP2040 120 MHz · 21 | 1,292 | 192 | 171 | 698 µs | 4,666 µs |
| RP2350 120 MHz · 33 | 1,208 | 108 | 94 | 710 µs | 4,679 µs |
| RP2350 150 MHz · 42 | 1,197 | 97 | 84 | 714 µs | 4,697 µs |

A late result misses the slot where it belongs. Correct samples computed before a stop do not prove continuous delivery. No physical output, audio interface or microphone was used for R33.

## What ran where

- **Code.** Reused [R22](../spread/spread.hpp) at `3213e96081f2b9c02cb83cd99e9d1b40303ecd33` unchanged. The solo node allocates all three groups on core 0. Each voice calls DSP-VM's [native fm2](../src/native.cpp) kernel 7 with the same phase increments, velocity, envelope and CC74 colour curve. Fixed16, 32-bit phase, 15-bit rounded interpolation. The fixed packet map and checksum match the R22 fixed run.
- **Score.** 3,300 slots × 32 mono frames at 48 kHz, or 105,600 frames. Three unison D notes, pedal, dense chord, repeated strikes, stealing, releases and a second chord. The first nonzero frame was 19,297 in every run. Each complete take ended with two steals, one ignored release, zero active voices and zero clipped samples.
- **Measured on RP2350.** [work.cpp](work.cpp) clocks core 0 at 120 or 150 MHz and checks the clock counter. The measured microseconds cover processing, gate packing, mixing, trace, PCM capture and the staging copy when on time. USB runs between jobs and can contribute to backlog. The timer resolution is 1 µs. There was no PSRAM, flash or SD sample traffic.
- **Modelled on RP2350.** Input slot k is ready at `ceil((k+1) × 2000 / 3)` µs. The target is k+3, two slots ahead at service time. A three-frame guard precedes the staging copy. The eight-slot ring stops at seven occupied, including the received slot, or 4 ms of backlog. The model omits PIO, DMA, FIFO lookahead and physical bus contention. M33 publication counts use this model. R22 measured DMA positions.
- **Validation.** 2 RAM trials and 21 installed runs produced 19 full scores and 4 intentional overruns. [measure.py](measure.py) compared **1,718,720 PCM16 samples** directly against [an unpacketized render](reference.cpp) sharing the voice kernel. All matched, including partial runs. It also checked a rolling hash from frame zero. The first 600 silent slots use only the rolling check. Raw samples were discarded. The 18-voice digest matches R22. Replaying only the first 1,292 slots of the 21-voice reference also reproduces R22's overrun hash.

## Reproduce without a device

Run from `labs/dsp-vm` with C++20 and Python 3.11 or later. These commands do not open USB, serial or audio.

```sh
bash r33/build.sh --host
python3 -B r33/check.py
python3 -B r33/test_guards.py
bash spread/check.sh
```

[check.py](check.py) regenerates the reference, verifies the saved capture digests and recomputes timing summaries. [test_guards.py](test_guards.py) substitutes local fakes for device access. To also compare both RAM trials and the installed build byte for byte, set `PICO_SDK_PATH`, then run

```sh
bash r33/build.sh
python3 -B r33/check.py --images
```

The exact build uses Pico SDK 2.1.1 `bddd20f928ce76142793bef434d4f75f4af6e433`, TinyUSB `86ad6e56c1700e85f1c5678607a762cfe3aa2f47`, Arm GCC 12.2.1 and Ninja. [CMake](CMakeLists.txt) selects ARM-S, `copy_to_ram`, `-O3 -mcpu=cortex-m33 -mthumb -march=armv8-m.main+fp+dsp -mfloat-abi=softfp -mcmse -std=gnu++20`, exceptions and RTTI off. The build pins the SDK date. No flash UF2 is produced.

**Timing viewer.** Run `python3 r33/view.py` to inject the first installed take at each setting into `build-r33/Voices.src.html`. With the Visual Explainer kit installed, run `node ~/.agents/skills/visual-explainer/kit/render.mjs build-r33/Voices.src.html`. Open the resulting `Voices.html` offline and select 36, 39 and 42 voices at 150 MHz. Drag across the chord to see work and backlog per slot.

For an authorized future repeat with the confirmed image, [check the isolated board first](RECOVERY.md). Then `python3 r33/measure.py fm33 150 30` requests one attended, silent 30-voice take and verifies it in memory. New results go to ignored `build-r33/`. The experiment never runs at startup.

## R16 handoff

For a direct native comparison use `fm33`, 150 MHz, width 10 (30 voices), UTC `20261220T040021Z`. The peak synth time was 474 µs, mix 4 µs, peak whole job 551 µs, p99 517 µs, rolling hash `f48792b7`. For the matched RP2040 run use 120 MHz, width 6, UTC `20261220T035930Z`, hash `13b1a11a`. Compare the same native kernel and score when isolating dispatch and memory placement. Keep real transport load as a separate variable.

| Memory in bytes | RP2040 R22 solo | RP2350 R33 installed |
|---|---:|---:|
| Linked SRAM span through BSS | 248,868 | 286,008 |
| Reserved stack | 8,192 | 8,192 |
| Remaining after those reservations | 13,276 | 238,280 |
| PCM comparison area within span | 172,800 | 172,800 |
| Three rings within span | 24,576 | 24,576 |
| Per-job timings within span | 0 | 26,400 |

These link-time reservations include alignment. Actual stack usage remains unmeasured. In `build-r33/fm33.elf` the runner is at `0x2000153c`, FM voice at `0x20003460`, lookup table at `0x200098f4`, node at `0x2000a1a8`, rings at `0x2000e000` and BSS ends at `0x20045d38`. The binary occupies 53,528 bytes, padded to 57,344 in flash. External RAM on this board is unconfirmed. By capacity alone the planned 8 MiB could hold 39 full mono PCM16 takes before reservations. No bandwidth, latency or extra voices are inferred.

**Trace format.** Each [CSV](results/bench.csv) row is a UTC take on 20 December 2026. Decompress [timing.bin.gz](results/timing.bin.gz) and read each row's `slots` consecutive records in file order. Each little-endian `<HHHH` record holds work, start lag, synthesis and mix in µs. Slot numbers start at zero. `work`, `synth`, `mix` and `maxLag` are maxima. `worst` is the maximum of paired lag and work. `total`, `render` and `mixing` are sums. `slow` counts long jobs and `late` counts missed publications. `sha256` covers the captured suffix from frame 19,200 through the last computed frame. `hash` covers every computed sample.
