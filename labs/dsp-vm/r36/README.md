# R36 · Timing the shared pool on a real RP2350

[Interactive timings](https://ai.dweomyr.it/minimidi/dsp-vm/pool.html#timing) · [Setup and voice timings](results/stages.csv) · [Score runs](results/jobs.csv) · [Recovery](results/handback.txt)

**Keep the 1 KiB pages. Compact during setup.** On a 150 MHz Cortex-M33, changing a fragmented layout and rendering the next held FM1 block took **1,243 µs** with the [R35 loader](../r35/pool.hpp). Validating a fixed image once and using a temporary 64-byte index reduced that to **432 µs**. Opening that image now costs **721 µs**. A block lasts 666.67 µs.

The second build is an experiment for a trusted, immutable image already in memory. It still validates all nine payloads. Validate again whenever the image changes. Leave time for the rest of the voices, mixer and I/O. The measured 432 µs only includes **one** voice after the change.

## Setup on 64 pages

Microseconds, simultaneous SRAM and flash DMA reads, 200 repetitions per build. Each row gives the median and maximum. Bold rows are directly timed sequences. The substeps already include rebinding where needed.

| Work | Original | Verify once + page index |
|---|---:|---:|
| Open and validate | 27.6 / 27.7 | 721.1 / 721.4 |
| Load the four FM sounds together | 172.7 / 172.9 | 35.9 / 35.9 |
| Reject the fragmented layout | 595.8 / 596.2 | 36.2 / 36.2 |
| Move 33 KiB | 467.9 / 468.1 | 215.3 / 215.4 |
| Add VM, sine table and four programs | 672.6 / 673.0 | 114.5 / 114.6 |
| First six-operator VM block | 102.2 / 102.4 | 102.3 / 102.5 |
| **Move 33 KiB → add VM → first block** | **1,242.9 / 1,243.5** | **432.4 / 432.5** |
| Activate the other three VM entries | 21.3 / 21.3 | 20.9 / 20.9 |
| Move 37 KiB including the VM | 470.4 / 470.7 | 245.1 / 245.2 |
| **Move 37 KiB → resume one VM voice** | **572.8 / 573.1** | **347.6 / 347.8** |
| Rebind 30 movable references only | 12.9 / 13.0 | 12.9 / 13.0 |
| Release the VM entries | 14.6 / 14.6 | 14.1 / 14.2 |
| Move 63 KiB down one page | 629.1 / 629.2 | 399.8 / 399.9 |

**Where the time went.** R35 checks each newly requested part before checking available space. This charged almost a full block even when the longest gap was six pages and the VM needed ten. The alternative in [link.py](link.py) moves these checks to image open. It also replaces the nested search through 64 owners for each page with a temporary owner index. The index lives on the setup stack. The original source stays intact. The linked addresses differ between builds, so small timing differences may include placement effects.

The FM1 test preserves the same note through 17 native blocks, 95 VM blocks and 48 native blocks. At block 17 it requests FM1 as the first interpreted entry, using the same page layout as R35's FM2 example. It moves the already loaded VM at block 43. The 63 KiB test separately forces overlap and checks the resumed voice and 47 KiB of other data. Playback is parked during moves.

## What fits while playing?

Each voice renders 32 frames at 48 kHz. A native block calls its operator kernel directly. The loaded VM executes the assembled `native`, `write`, `ret` hook per sample. These medians include the block entry and state capture. Both DMA streams are active on the original build.

| Algorithm | Native µs | VM µs |
|---|---:|---:|
| FM2 · two operators | 17.85 | 75.13 |
| FM1 · six operators | 44.17 | 102.05 |
| FM5 · six operators | 46.54 | 104.42 |
| FM32 · six operators | 52.69 | 110.44 |

The following limits use the **paced score**, with the additional cost of note allocation, packing, mixing, digital capture and staging. Each completed take contains 3,300 jobs. The strict limit requires every job to finish inside 666.67 µs. Peaks below are the worst measured across both builds with both reads active.

| Path | Strict voices | Peak job | Next result |
|---|---:|---:|---|
| FM2 native | 33 | 645 µs | 34–36 each had one slow job, zero late deliveries. At 37, 441–446 deliveries were late. |
| FM2 VM | 8 | 634 µs | 9 exhausted the ring. |
| FM1 native | 14 | 658 µs | 15 exhausted the ring. |
| FM1 VM | 6 | 645 µs | 7 exhausted the ring. |

At 30 native FM2 voices the score matched hash `f48792b7` with a 586 µs peak under competing reads. R17's older 30-voice swap run peaked at 561 µs. The R36 fixture uses a shared callable kernel, a larger state layout and different controls. The difference cannot be attributed to relocation alone.

## Evidence and bounds

- **Hardware** was the isolated RP2350 QFN80, Arm secure Thumb, internal SRAM only, GCC 12.2.1, Release, Fixed16, phase32 and rounded 15-bit FM interpolation. The measured clock was 150 MHz. No external RAM, user media, microphones or physical audio were used.
- **Timing** uses SysTick at the core clock for individual operations. An independent 1 ms check confirms the rate. Counter cost is included. The paced score uses the same microsecond clock, 32-frame scheduling, eight-slot ring and +3 slot target as R16, including the three-frame guard. The DMA readers use [R16 traffic](../r16/traffic.hpp) with 32-bit words every 128 and 512 clocks from separate 32 KiB SRAM and XIP windows. These are controlled loads. TDM endpoints and the SD card are simulated.
- **Code** comes from R35 `a00248da065a`. The two-pass link binds 21 resident functions and verifies the exact staged bytes. Both images run from RAM, including the 14,872 bytes of simulated source data. A real SD transfer would add its own delay. The 64 KiB pool, 9,256-byte workspace, 252-byte pool state, 368-byte directory and test buffers all fit. Observed maximum stack watermark was 1,264 bytes. The earlier [Studio link budget](../r35/HANDOFF.md) remains separate from this timing harness.
- **Correctness** covers 66 validated takes, 1,000 setup trials, 10,240 individual voice blocks and 113,265 paced jobs across 40 scores. The host compared 2,856,480 captured PCM16 samples exactly, including overloaded prefixes. Full rolling hashes include the leading silence. A late job can still compute correct samples. No claim is made that a missed delivery would sound clean.
- **Voice state** was compared against the desktop C++ reference for all 160 blocks of each direct phrase, including feedback and envelope. For setup, each batch checks all 100 iterations against the same digest, then returns one complete phrase for byte comparison. The FM1 polyphonic score extends the R16 note allocator with four additional oscillators, seeded phase increments and feedback. The original FM2 score is independently checked against R35.
- **Recovery** used R33's early watchdog and USB serial BOOTSEL. A host checker import collision discarded the first native test before comparison. The corrected test was repeated. One intermediate firmware restart missed its six-second CDC window, returned to the same ROM and resumed after full identity and application verification. The repeated pilot, final round trip and 11-second idle check passed. The board was released at 13:02:16 UTC, confirmed silent `fm33`, no flash writes. [Selected log](results/handback.txt) · [Board procedure](../r33/RECOVERY.md)

## Offline replay

From `labs/dsp-vm` run `bash r36/check.sh` with the Pico SDK, CMake, Ninja, picotool 2.1.1, Arm GCC 12.2.1 and Python 3. It builds and checks both RAM images, rebuilds the reference and validates every stored record. No device is opened. For the page, use the [R35 web commands](../r35/README.md#reproduce).

[records.csv](results/records.csv) lists takes in [timing.bin.gz](results/timing.bin.gz) order. Concatenate the uncompressed little-endian records using each row's `trace` byte count. Bus masks 0, 1, 2 and 3 mean idle, SRAM, flash and both. Images `r36` and `r36p` are the original and the verify-once alternative.

| Key | Raw trace per item |
|---|---|
| S + bus | 18 unsigned 32-bit cycle counts in [Setup](work.cpp) order, divided by 150 for µs |
| N or V + bus | One unsigned 32-bit cycle count per block, 160 blocks each for FM2, FM1, FM5 and FM32 |
| Entry + bus + two-digit voices | Four unsigned 16-bit µs counts for work, lag, synth and mix. Entries 0/1 are native FM2/FM1 and 4/5 their VM counterparts. |

The historical [attended runner](session.py) requires its matching live assignment and is closed. No UF2 is published. A future physical run needs a fresh assignment and verified recovery.
