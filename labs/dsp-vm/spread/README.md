# R22 · One FM instrument, three boards

**48 voices across three RP2040s, 18 on one.** The 48-voice score matched the single-renderer software reference twice. Three identical strikes arrived together. Removing C mid-chord cut its held note. A and B finished playing.

These are clean **tested counts** for DSP-VM’s native Fixed16 `fm2` voice at 120 MHz. We increased solo load in threes. At 21 voices A overran. The split fixture ends at 16 voices per lane. Its full-load result leaves little room for extra work. **I would start at 12 per board** for this configuration. At 36 voices A’s worst measured job was 547 µs in a 667 µs slot.

[Bench records](results/bench.csv) · [Silent return](results/handback.txt) · [Engine and score](spread.hpp) · [Native reference](test.cpp) · [R02 timing source](../../audio-buffers/docs/results/README.md)

## Play the same event three ways

```text
             A sends one stamped set of gates and CC74 at slot k
                ├── A renders locally ── holds its sum ───┐
                ├── B renders ────────── D1 at k + 3 ────┼── A adds into PCM16 → SRAM
                └── C renders ────────── D2 at k + 3 ────┘
```

- **Solo.** A renders all three groups. The other boards keep the wire clock and DMA workload present. A ignores their return lanes. The offline test also renders straight into a single accumulator without packets.
- **Split.** Each board renders a third of the same instrument. The gate map goes out on D0. The sample loop uses the existing [native operator 7](../src/native.cpp), two phase accumulators and a local envelope. Shared CC74 moves the modulator level through a triangle sweep.
- **Loss.** Under the same split score, C sends an empty invalid slot at 2,100 and physically releases its TDM data pin after that slot. It stops both listeners. No cable removal or power cycling. A mutes the missing contribution immediately, retires C after two consecutive misses and gives later notes to A and B. Rejoin requires a new take. A corrupt single slot in the host test affected that slot alone.

The clock and [wire format](../../audio-buffers/src/wire.hpp) come from Audio Buffers revision `79af7e0`. One frame has 16 PCM16 positions per lane. One 1,024-byte slot holds 32 frames at 48 kHz. With lead +2 each worker reads slot 99 during 100 to prepare 102. R22 has its own fixed channel map. Channel 0 carries the role, slot, modulation and checksum. A’s channels 1–3 each hold 16 gate records. A record occupies two 16-bit cells for press ID, release flag, key and velocity. Each remote return uses channel 1 for mono PCM. A retains its local sum for the corresponding wire slot, widens the three signals and saturates once.

The renderer starts with zero phase. The first D4 gates travel at slot 600, frame 19,200. **All three first nonzero contributions landed at 19,297**, a spread of zero samples and an offset of 97 frames (2.021 ms) on the wire timeline. The first 96 come from the R02 hop and the final one from phase zero. A can inspect that block after reception. This measures aligned digital samples. Key scanning, USB, an output block and conversion to acoustic sound are outside this timing.

## What happens to a held note

The finite score keeps the tag A returned for each press. Three D4s go to three different owners. The pedal goes down at 670, the first two keys lift at 690 and 710, and their releases start together at 740. The third stays down to 840. A reuses empty slots first, then release tails, then the oldest held press. A new strike at 1,350 steals the oldest held slot. The old release at 1,360 does nothing. At 1,420 the next strike takes a release tail. The score supplies distinct press IDs. Resolving overlapping raw MIDI Note Offs upstream remains a musical policy.

| Full 48-voice take | A | B | C |
|---|---:|---:|---:|
| Attacks | 30 | 30 | 28 |
| Matched releases | 29 | 30 | 28 |
| Active at end | 0 | 0 | 0 |
| Attacks with C lost | 35 | 35 | 18 |
| Matched releases with C lost | 34 | 35 | 17 |

One stolen held press consumes no release. Stealing the tail follows an already matched release. Under loss, one more release belongs to C’s abandoned voice. C freezes with that one voice in its stopped state. A retires the binding. **Both survivors finish empty**, including the final 32-note attack at slot 2,400. No stolen or abandoned release cuts its replacement.

## RP2040 measurements

Each run is 3,300 slots, or 2.2 seconds. A keeps the 86,400 mono samples from slot 600 onward in SRAM. We read those bytes via SWD after the PIO machines stopped, compared every sample with the host and kept only digests and metrics. The rolling 32-bit trace covers all 105,600 frames including initial silence. Values here are peak microseconds from the board timer. The jobs include checking, dispatch, rendering, mixing, counters, capture and publication. The maxima for individual stages can occur on different slots.

| Lane checks | Voices | Max A job | A render | Two returns¹ | Sum² | Result |
|---|---:|---:|---:|---:|---:|---|
| General R02 | 18 solo | 644 | 529 | — | 12 | Exact |
| General R02 | 18 split | 498 | 176 | 207 | 12 | Exact |
| General R02 | 30 split | 655 | 294 | 207 | 12 | Exact |
| General R02 | 33 split | 696 | 324 | 207 | 12 | One long job, exact |
| General R02 | 36 split | 730 | 353 | 207 | 12 | 38 missed sends |
| Fixed map | 18 solo | 625 | 528 | — | 10 | Exact |
| Fixed map | 21 solo | 698 | 616 | — | 10 | Overrun at slot 1,292 |
| Fixed map | 18 split | 308 | 177 | 34 | 10 | Exact |
| Fixed map | 36 split | 547 | 353 | 34 | 10 | Exact |
| Fixed map | 48 split | 719 | 469 | 34 | 10 | Exact twice, B/C peaked at 508 each |
| Fixed map | 48 with C lost | 719 | 469 | 34 | 10 | Exact against the loss reference |

¹ Checking and unpacking two remote slots. ² Adding the three aligned streams, counting clipping and storing PCM16. Trace analysis runs outside this timer. At 48 voices the sum averaged 9.6 µs per 32 frames. The whole job averaged 273 µs on A, including the quiet sections.

**Why the jump at 36 voices?** The general loop visits all 16 positions per frame. The fixed map checks channels 0–3, folds the other 12 zero positions into the same checksum in one step and checks every padding word for unexpected data. The arithmetic matches R02 on valid R22 packets. The tests compare 4,096 cases and corrupt each of the 512 positions individually. This optimization depends on that map. Different payloads need a corresponding check.

**Why can 719 µs work?** The output target is two slots ahead during service, with a three-frame copy guard. One long job recovers in the next slots. Sustained delays fill the DMA ring. The 21-voice solo case missed 171 publications and hit the overrun guard during the dense chord. Both followers stopped on clock loss. The guarded runner halted the trial and verified return to flash.

### Digital limits

- **Skew and modulation.** Full signal equality includes the CC sweep. Deliberately applying CC74 a slot late on C in software changed 15,860 samples, by up to 53 PCM counts.
- **Headroom.** The clean peak was 30,601 (−0.59 dBFS), with no clipped samples. A software stress chord of 48 phase-aligned D4s at velocity 127 clipped 2,438 of 3,200 frames. The mixer preserves sums up to final saturation. Lower the instrument level for that kind of unison.
- **A missing return.** The C loss at frame 67,200 made an 819-count step instead of 51. A click is possible. Its missing voice changes samples through frame 73,181, about 125 ms. Later notes match again. We used silence immediately, without a fade or replay.
- **Missing commands.** With the general check at 36 voices, B and C each missed 38 control slots. Their phase stalled in those slots. The capture differed on 6,141 frames, maximum error 21,108, spanning frames 45,600–51,743. This is a more severe discontinuity than a lone bad return. All limits are digital. No loudspeakers, host playback or microphones were used.

## Target and evidence

The boards ran the single-core Cortex-M0+ build from SRAM. The linked span through BSS was 248,868 bytes, including 172,800 for private comparison and 24,576 for three DMA rings. An 8,192-byte stack was reserved separately. The [M33 build](model.cpp) links a complete three-peer simulation with an 82,900-byte span plus stack. It uses Armv8-M Mainline, Thumb and softfp. It has no physical pin assignment.

**RP2350 estimate only.** At 150 MHz an unchanged cycle count would take 575 µs for the worst 48-voice job and 438 µs at 36 voices. A 100 µs bus stall would push the former to 675 µs, past one slot. These are sensitivity estimates. The M33 and memory system have not been measured. Keep live state, code and imminent blocks internal. The planned 8 MiB PSRAM could hold 39 full 105,600-frame mono traces before reservations. The stock configuration needs none. Flash payload, SD traffic and PSRAM traffic are all zero in this SRAM trial. Concurrent storage contention remains unmeasured.

### Reproduce offline

From `labs/dsp-vm` run these commands. Neither script accesses devices.

```sh
bash spread/check.sh
bash spread/build.sh
```

The first compares the two checksum paths, runs ASan and UBSan, tests the 16 widths with an independent unpacketized render, and checks 11 matching capture digests and the two overload records. The second cross-compiles both targets. The existing [R02 suite](../../audio-buffers/tests/check.sh) also matched 21 capture digests and its standard and loaded fixtures.

The CSV has one A/B/C triplet per trial on 19 December 2026 UTC. Modes 0, 1 and 2 mean solo, split and loss. Width is the per-lane capacity. End 1 is complete, 3 is no clock, 5 is overrun and 6 is C’s intentional withdrawal. Work is the peak service time. Worst includes backlog. Slow counts jobs above 666 µs. Total, render, mixing and receiving are cumulative microseconds. The shorter column names give their maxima. Hash is the rolling sample trace. SHA-256 covers only the post-silence capture on completed A runs.

The [operator record](session.py) is restricted to this expired assignment. Its SRAM loader follows R19 and uses R02’s checks, the Probe Hub lock and watchdog reset. Both the installed image and the experiment set up a stack guard. The first attempt failed its UART identity check before arm. Each board returned to verified flash. The subsequent loader returned the MPU to reset state during the halted image handoff and confirmed the new guard before arm. C’s cumulative UART error counter rose by one during an intermediate preflight. All measured returns and stop acknowledgements were checked. [Final verification](results/handback.txt) ended at 22:06:44 UTC with all three original images running. Flash, probe firmware, card and libraries stayed unchanged.
