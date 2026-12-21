# R82 · Soft Keys on YD A

[Try the measurements](https://ai.dweomyr.it/minimidi/dsp-vm/starter.html#yd) · [Board results](results/summary.csv) · [Firmware sizes](results/links.csv) · [Silent handback](results/handback.txt)

**Keep eight Soft Keys voices at 1/16 gain for R55.** The hardest eight-note chord used 61% of a 32-frame interval. All seven scores passed at both block sizes, including repeated attacks, with 0 late blocks out of 22,050. Eight loud A4s in unison left 6.06 dB of digital headroom. The shared and compact tables produced matching PCM checksums. Reusing the FM sine was faster and saved 528 bytes each in flash and SRAM in the R64 RP2040 links.

On the page, pick **Big chord → 32 frames**. Tap a row to load the exact score and press **Listen**. Switch to **8 × A4** to see how gain affects clipping. The WASM player renders the complete score even when the YD missed a deadline.

## What fit

One physical YD RP2040, one core at 125 MHz, internal SRAM, 48 kHz, Fixed16, 32-bit phase. Each row gives the worst block in the same eight-key D minor chord, including the first attack. The two-slot versions steal down to two voices. Times in µs. Late counts are per take.

| Instrument | Slots | Gain | 32 frames · 666.67 µs | Late / 900 | 64 frames · 1,333.33 µs | Late / 450 |
|---|---:|---:|---:|---:|---:|---:|
| Soft Keys, shared FM sine | 8 | 1/16 | **407.840** | 0 | **777.992** | 0 |
| Compact, separate 256 points | 8 | 1/16 | 430.368 | 0 | 823.048 | 0 |
| Native using Duo’s NEXT sine | 8 | 1/16 | 379.168 | 0 | 720.648 | 0 |
| Duo VM expanded | 8 | 1/16 | 14,337.024 | 750 | 28,255.976 | 375 |
| Native shared | 2 | 0.2 | 131.312 | 0 | 231.152 | 0 |
| Native compact | 2 | 0.2 | 136.944 | 0 | 242.416 | 0 |
| Native NEXT | 2 | 0.2 | 124.144 | 0 | 216.816 | 0 |
| [Original Duo VM](../examples/duo.rack) | 2 | 0.2 | 3,840.848 | 750 | 7,396.240 | 375 |

The fastest version, native NEXT, matched Duo’s PCM hashes at both gains. It trades sine accuracy for speed. R64 measured [41.05 Q15 steps RMS error](../r64/results/wave.csv) against an ideal sine, versus 1.35 for both interpolated tables. Duo keeps editable envelope CCs. Its sample loop reads a shared gate, computes ADSR with time conversion and integer division, branches, and runs NEXT and three multiplies. It cannot use the [straight native chain](../../usb-descriptors/ensemble/dsp-vm/src/vm.cpp). The native bank carries integer remainders between samples and fixes the envelope defaults. This test measures those complete paths. It gives no general VM voice limit.

### Finding the first miss

A separate 16-slot bank takes consecutive notes starting at MIDI 36, alternating sources, velocity 32. Start together at frame 0, release at 12,032, end at 24,576. A pass requires **every** block to fit. Repeats around the first failure ran in forward and reverse order, for three total takes. All three agreed.

| Table | Frames | Last pass | Worst µs | Spare µs | First late | Late blocks across three takes |
|---|---:|---:|---:|---:|---:|---:|
| Shared | 32 | 13 | 655.896 | 10.77 | 14 | 6 / 2,304 |
| Compact | 32 | 12 | 637.744 | 28.92 | 13 | 3 / 2,304 |
| Shared | 64 | 14 | 1,331.240 | 2.09 | 15 | 195 / 1,152 |
| Compact | 64 | 13 | 1,308.536 | 24.80 | 14 | 144 / 1,152 |

Compact’s 13-note attack took 692.504 µs at 32 frames. Its held block peaked at 503.712 µs. Counting only sustained notes would miss that failure. At 64 frames the shared table’s fourteenth attack leaves just 261 whole cycles. Allow room for the rest of the firmware.

Native trials cover 1–24, 32 and 48 simultaneous notes. Counts above 16 layer two or three 16-slot banks and sum their outputs. The VM loads a real DVR1 of each size tested (1, 2, 3, 4, 8, 16). Even one voice missed with 1,877.992 µs at 32 and 3,706.192 µs at 64. No pressure chord clipped.

## Digital acceptance for R55 and R83

Use [R64’s input events](../r64/results/events.csv) in row order, [render lengths](../r64/results/render.csv) and [mapping and hash recipe](../r64/HANDOFF.md). Start each score from silence. Subtract the block start from absolute frame numbers. Preserve the one-based source and channel before fan-in. Feed the list directly to `starter::Keys<starter::Shared>`, mix wide and saturate once. Upstream batch limits can spread a chord.

| Dry Soft Keys score | Expected result | PCM hash |
|---|---|---|
| `touch` | Velocities 31, 63, 95, 127 | `b71a740e` |
| `pedal` | Two sources share D4. Lift CC64 at 40,320. Last nonzero frame 49,916 | `598e64d4` |
| `chord` | Peak 10,571, no clips | `c3505049` |
| `unison` | Eight A4s peak at 16,312, no clips | `c7f2f80d` |
| `steal` | Ninth attack at 6,027, stale off at 6,101, F5 takes the release slot at 8,000 | `1a687173` |
| `short` | Key up at 233 during attack | `e784f72c` |
| `note` | A4 held for 14,400 frames | `f9f15964` |

Duo ×8 at the original 0.2 gain clipped 15 samples in the chord and 1,256 in unison (peak 52,192). At 1/16 gain it reached 16,304 in unison without clipping. Stock Duo at two voices also stayed clean. Every take ended with zero active voices and at least 64 silent frames.

All 126 combinations of nine paths, seven scores and two widths matched R64 in frame count, active voices, first and last nonzero frames, peak, clips and PCM hash. Each of the 242 physical trials and 52 repeats also matched the corresponding host reference. The board processed 9,586,944 mono samples. It sent counters and hashes over UART. Full sample streams stayed on the host for the separate R64 native and WASM replay.

## Memory and the unified build

Physical high water in bytes across the seven scores, all widths. Static state is counted once per loaded instrument.

| Bank | Object | Live heap | Load heap peak | Load stack | Render stack |
|---|---:|---:|---:|---:|---:|
| Native two | 332 | 0 | 0 | 272 | 1,712 |
| Native eight | 524 | 0 | 0 | 272 | 1,720 |
| Original Duo | 2,376 | 12,339 | 12,910 | 22,832 | 2,368 |
| Duo ×8 | 2,376 | 22,419 | 23,046 | 22,804 | 2,368 |

Native RAM matched 268 shared + 32 per slot. The existing Rack object and 8,979 shared + 1,680 per voice in live heap matched the [R64 Arm estimates](../r64/results/objects.csv) at two and eight. The three-voice case reserves an extra 56-byte part. The 16-voice package retained two additional bytes beyond the linear estimate.

No measured C++ allocations or frees during rendering. [Counters](board.hpp) sum requested payload through new/delete, excluding allocator metadata and fragmentation. The dyed 32 KiB stack includes harness, score and caller overhead with a 64-byte margin below the current SP. Treat it as observed high water. **Check the loading stack separately** before putting the Rack loader on a small application stack.

[Combined Studio links](results/links.csv) include stock banks, mixer, USB, Lua, sequencer, controls, two embedded 752-byte DVR1 packages and three native alternatives that reuse one 524-byte slot. Compare with the corresponding stock build. All sizes in bytes, no external memory.

| Target and DSP optimization | Flash | Increase | Static SRAM | Increase | Space below stack before heap |
|---|---:|---:|---:|---:|---:|
| RP2040 · usual hot files `-O3` | 1,467,380 | 12,240 | 194,112 | 10,288 | 59,840 |
| RP2040 · trial `-Os` | 1,449,508 | 7,616 | 176,240 | 5,664 | 77,712 |
| RP2350 · usual hot files `-O3` | 1,453,720 | 11,856 | 189,508 | 9,992 | 326,588 |
| RP2350 · trial `-Os` | 1,437,552 | 7,344 | 173,340 | 5,480 | 342,756 |

The standard [R64 links](../r64/results/arm.csv) isolate each option. On RP2040, shared adds 3,496 flash / 3,884 static RAM, compact 4,024 / 4,412 and Duo 896 / 16 plus heap. [Maps](maps.py) check one copy per table. Flash includes the initial image for data and hot code copied into RAM. Studio normally overrides `-Os` on vm, native and rack with `-O3`. Both profiles linked. Only the standalone SRAM replay at `-Os` was timed.

[The integration](studio.py) selects test banks at cold start. Banks 2–6 are shared, compact, native NEXT, gentle Duo ×8 and original Duo. The [host desk test](results/studio.txt) checks two simultaneous sources, matching channels, release to silence and Panic, then restores stock and runs the normal Studio regression. Bank IDs are private to the test. The dry board replay separately covers pedal and steals.

**Next measurement for R55.** Start with [R76’s sustained switch and missing-sample replay](../r76/README.md). Time the entire stereo path with routing, the sampler, Ember and actual I/O before setting a combined voice limit. RP2350 figures here are links only. PSRAM, sustained streaming, interrupts, mixer contention and acoustic level remain outside this digital experiment.

## Reproduce offline

From `labs/dsp-vm` with C++20, Python 3.11, CMake, Ninja, Arm GCC 12.2.1, Pico SDK 2.1.1 at `bddd20f928ce76142793bef434d4f75f4af6e433`, Emscripten 3.1.64 and Node 22. Uses R64 `178443a1155736b2960c260080ef30865a5a277e` and the R08 Studio snapshot `68a258cb8d291e708386e02ea72895a77140dd26`. All staging is local to ignored build directories.

```sh
bash r82/check.sh --studio       # rebuild the RAM image, verify captures and compare both link profiles
bash r64/check.sh                # native, ASan/UBSan, WASM and saved PCM
bash tools/web.sh                # build lab pages with recorded measurements
node tests/demos.cjs http://localhost:8101/
```

[all.csv](results/all.csv) and [confirm.csv](results/confirm.csv) retain all 32 fields of each 128-byte UART record. [evidence.py](evidence.py) validates packet checksums, sequence, reference counters, pressure coverage, memory and deadlines before comparing [summary.csv](results/summary.csv). Rows group by path, scene, width and stress note count. The summary takes maxima across repeats and sums blocks and misses. `at` is the frame of the slowest block’s start. Mean, median, p99, worst and phase times are cycles, 125 cycles/µs. For multi-event scores the phase columns use elapsed time and final lift. Use the single-attack pressure rows for separate envelope stages.

[The timed loop](trial.hpp) counts event application, synthesis, mix, peak and clip checks and PCM saturation with the 24-bit core SysTick. The 5 ms clock check counted 624,994 ticks. The maximum measured window took 7,056,382 ticks. Misses count blocks above 83,333 or 166,666 cycles. The replay ran as fast as possible with no I/O pacing. Event list construction, hashing, sorting, transmission and watchdog service were outside the interval.

## Bench release

[Supervised slot A only](yd.py), confirmed power and probe wiring, UID `5044187888936B1C`. The two preliminary runs were excluded. The first returned no UART identification and the probe error count incremented once. Cause uncertain. The revised handshake checked startup and clock over SWD. A 12 s host wait then expired during the overloaded 16-voice VM take. Raising only that wait to 40 s allowed the complete trial, with deadlines unchanged. Every attempt restored and verified the original image. The error counter stayed steady throughout the scored runs.

[Final release at 23:21:39 UTC](results/handback.txt) verified the original 49,152 flash bytes, advancing heartbeat, GP2–22 released, PIO idle and probe deselected at epoch 9955 with bridges off and lock released. No SD, other target, microphone or audio output was used. The hardware script checks the historical claim and reviewed image. Offline replay needs neither a probe nor an active bench.
