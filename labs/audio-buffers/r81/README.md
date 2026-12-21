# R81 · Count the writer changes

[Open the measured layouts](https://ai.dweomyr.it/minimidi/audio-buffers/?v=R81A#r81) · [Direction review](REVIEW.md) · [GP4 captures](results/bounded.tar.xz) · [Decoded replay](results/replay.json) · [Final log](results/bounded.txt)

**The updated [sustained trials](STREAM.md) use a 16-bit data sync, test the tighter gaps and include the allocation simulator.** The short captures below use the original 32-bit data sync.

## Why the count changes

[R39](../r39/README.md) reserved a whole blank word after each active word. This allowed the three payload words to change owners freely. We chose the wide spacing for the first shared-wire trial after [R72](../r72/README.md) found ambiguous level crossings at eight blank bits on separate wires. Neither the PCM sample size nor the PIO requires a 32-bit gap.

A keeps the wire from the number through the end of its audio. B and C take contiguous turns and swap order each frame. That leaves three changes including the return to A, with no gaps inside a board’s turn. The turn is a reservation. The PIO still pulses each enabled bit separately.

At 48 kHz, 256 bits per frame and nominal 12.288 MHz BCLK, subtract the 32-bit number and three guards. Every complete 16 bits left over carries one 48 kHz mono stream. The count assumes no other recurring traffic. All three boards receive the same streams.

| Equal gap | Nominal gap | A + B + C | Mono | Whole stereo pairs | Residual bits |
|---|---:|---|---:|---:|---:|
| 32 bits | 2,604.2 ns | 4 + 2 + 2 | 8 | 4 | 0 |
| 16 bits | 1,302.1 ns | 3 + 4 + 4 | 11 | 5 | 0 |
| 8 bits | 651.0 ns | 4 + 4 + 4 | 12 | 6 | 8 |
| 4 bits | 325.5 ns | 5 + 4 + 4 | 13 | 6 | 4 |

### Bit positions in the first frame of sessions 200–203

All ranges are inclusive. Bits 0–31 carry A’s number. In the next frame B and C exchange positions. The last writer also drives any test bits, so every gap has exactly the selected length even at wrap.

| Gap | A PCM | B PCM | C PCM | Test bits | Blank bits |
|---|---|---|---|---|---|
| 32 | 32–95 | 128–159 | 192–223 | — | 96–127, 160–191, 224–255 |
| 16 | 32–79 | 96–159 | 176–239 | — | 80–95, 160–175, 240–255 |
| 8 | 32–95 | 104–167 | 176–239 | 240–247 | 96–103, 168–175, 248–255 |
| 4 | 32–111 | 116–179 | 184–247 | 248–251 | 112–115, 180–183, 252–255 |

## Physical method

The [single firmware](../r39/bench.cpp) selects A, B or C by verified UID and strap. [The encoder](grouped.hpp) shifts both follower windows from 40–247 to 44–251 without increasing the queue size. This tests a real four-bit gap before the next number. The other maps leave more idle clocks within the same window. We checked the generated instructions and the [enable and pull tests](REVIEW.md) with the new image before taking shared turns.

Each session uses the R39 in-band proposal, three positive votes and commit. The ID and per-frame number travel in A’s first 32 bits. A proposes a map word containing the gap, sample counts and test length. All three boards compare the votes against their local copy of that offer. The probe starts the phases and selects fault cases. It supplies no vote or grant. After the five setup frames come twelve consecutive data frames (250 µs). The four phases have eight unframed clock cycles each and host pauses between them. The data section measures packing capacity in a burst. Sustaining it will require continuous queue refill and a policy for renewing the grant.

The test samples cover all zero, all one, alternating bits in both polarities and per-board, per-channel patterns that change with frame and session. A common receiver samples GP4–7, taking only GP4 in shared mode. The [independent decoder](trial.py) checks raw wire bits at all three receivers, checksum, parked state, local clock counts and direction at every bit, including each released interval. The local clocks resolve which bit each writer used. They cannot resolve the instantaneous turn-off time on one common clock.

The [preflight](results/preflight.txt) and [first separate-wire session](results/split.txt) used the assigned probe and existing harness. The separate tests used A on GP4, B on GP5 and C on GP6, then the [isolated tests](results/isolated.txt) used one writer at a time on GP4. No wiring changed. The final session repeated those tests before starting shared GP4. Only A clocked GP8/9. The speakers and microphones stayed off. The test did not access the SD card, external RAM, codec lines or the separate RP2350.

## Short-burst results

All 15 shared sessions passed on 20 December 2026. Each full session covered all six handoff directions. The table counts only 13 full sessions, including the rejoin. Each burst has 24 changes inside frames plus 11 wraps. The last silent interval before clocks stop has no following writer.

| Gap | Data frames | Changes | Opposite boundary values | PCM16 fields | Correct reads on A, B and C |
|---|---:|---:|---:|---:|---:|
| 32 | 36 | 105 | 30 | 288 | 864 |
| 16 | 36 | 105 | 39 | 396 | 1,188 |
| 8 | 36 | 105 | 37 | 432 | 1,296 |
| 4 | 48 | 140 | 43 | 624 | 1,872 |

Every local enable matched the expected bit positions. All three receivers read the last driven bit through all **455 gaps**, even at 32 bits. The next writer began with the opposite bit in 149 cases and every first bit matched. A retained input value alone says little about who is driving. The sampled direction records, static weak pulls and receiver data all matter. No sub-bit switching margin was measured.

In GN0233, withholding B’s vote prevented any audio transmission. In GV0243 B stopped after voting and A and C detected its absence without taking its slots. GP0253 restored the full 13 channels after a fresh unanimous grant. Late entry and damaged sync were also exercised twice on separate wires. In the first case B never drove. In the second the followers parked and A suppressed its payload from the third data frame.

Both passes through 12 isolated tests gave 96/96 PIO direction pulses per writer and last level, three matching windows in the slower pad recorder and no peer enable. The final pass counted 80/80, 77/82 and 86/82 pad rises respectively for A, B and C (low/high ending). Sampling missed some short pulses or the gap between them. The 48 peer pulls across two passes all moved every input as expected and cleared. The final archive expands to 11,163,257 bytes.

The common SRAM build for RP2040 at 120 MHz used 29,952 bytes of text, 160 data and 136,052 BSS. The RP2350 Arm build linked at 26,848 / 120 / 135,588 bytes. Only the YDs ran the fixture. The first outage was an import name collision in the host launcher before probe access. Importing the R39 runner by package fixed it. The native sanitizer check uses a non-PIE executable and a timeout after a host sanitizer startup failure. Both short-burst targets rebuilt successfully and all 38 corrupted records were rejected offline.

At 21:32:41 UTC the unchanged silent workbench was verified on all three YDs. GP4–9 enables, GP18–20 and both PIOs were idle. Probe slot 0 had all bridges off, epoch 8543. UART errors rose from 9/52/33 to 9/55/34 with no new overflows. Jill then extended the assignment to sustained traffic.

## Replay without hardware

Run from the Audio Buffers lab directory with the Pico SDK, Arm toolchain, GCC, Python 3 and Node in the Labs container.

```sh
bash r81/check.sh
bash r39/check.sh
python3 -B host/site.py
/opt/browser-venv/bin/python -Bu r81/browser.py
```

The first command rebuilds both targets and verifies the native model, archives, tamper tests and browser script. The second checks that the original fixture still builds and decodes its own captures. The last two refresh the existing workbench on port 8104 and check it plus the standalone file. A new physical session needs its own assignment. No board control is exposed in the browser.

[Separate](results/split.tar.xz), [isolated](results/isolated.tar.xz) and [final](results/bounded.tar.xz) archives use the [R39 record format](../r39/README.md#reproduce-from-the-lab-directory-without-hardware). In the [replay JSON](results/replay.json), each trial lists the raw GP4 readings as 32-bit hex words. Within each data frame the field rows give start bit, width, sender and the values read by A, B and C. Sync is 32 bits, PCM16 is 16 bits and the remaining short fields are test patterns. A missing field has no enabled writer.
