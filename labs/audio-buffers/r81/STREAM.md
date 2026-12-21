# R81 · 16-bit sync and tightly packed turns

[Try the allocator and inspect the measurements](https://ai.dweomyr.it/minimidi/audio-buffers/?v=R81A#r81) · [Short trials](README.md) · [Drive and release review](REVIEW.md) · [Machine-readable results](results/loads.json)

## What the three YDs did on GP4

**Fifteen mono streams passed with zero blank bits. Keep the margin adjustable.** With 16-bit sync, the default 4-bit gap fits 14 mono channels, seven stereo pairs, and four spare bits. Zero buys one additional mono stream. The experiment ran digital PCM16 patterns on physical boards. The speakers stayed off.

| 16-bit sync | Allocation | Independent 12 s runs | Frames per receiver | Sync wraps | Correct PCM16 reads across A, B and C |
|---|---|---:|---:|---:|---:|
| 4 blank bits | 6/4/4 once and 2/6/6 four times | 5 | 2,880,000 | 45 | 120,960,000 |
| 0 blank bits | 5/5/5, twice in each order | 4 | 2,304,000 | 36 | 103,680,000 |

All [R81A retests](results/aligned.tar.xz) passed at the chosen RX phase. Peak backlog was one complete frame. This table excludes an interrupted run on the previous firmware, described below. Each grant was independently approved and bounded. The 48 seconds at zero came in four separate runs.

**The first bit after wrap is sensitive to sampling time.** In GP1189, the passive reader one 120 MHz tick earlier disagreed with the number in 14,516 of 576,000 frames on B (2.52%) and 25,099 on C (4.36%). The counts are individual observations and can overlap. The other three zero-gap 16-bit runs recorded no early disagreements, including another ABC run. All five four-bit runs were clean at both phases.

| First early mismatch | Frame index | Early reading | Expected and received at normal phase |
|---|---:|---|---|
| B | 2,580 | `5C3A` | `DC3A` |
| C | 4 | `522A` | `D22A` |

Both first misses differ only at bit 0. C finished with a zero at bit 255 and A started the next number with a one. Frame 4 is inside the raw prefix, and frame 2,580 has the same preceding payload in the 16-frame pattern. Both early readers are passive. Only the first error per reader was stored in detail. These observations show that sampling time matters even on one harness. They do not prove a collision or establish why the earlier four-bit trial failed.

The [marker captures](results/loads.json) used separate signals for enable commands. The shortest intervals across all six directions were **23 ticks** for two blank clocks (191.7 ns), **13 ticks** for one (108.3 ns) and **3 ticks** for zero (25 ns). Each edge pair carries two ticks of timing uncertainty. There were 525, 420 and 420 observations respectively across the three observers. They include repeated views of the same handoffs. Actual pad release and contention current remain unmeasured.

Use zero automatically inside one sender’s turn. For different senders, use the widest gap that preserves the requested capacity within the selected profile. Keep four as the starting point for this rig. Use zero to reclaim the fifteenth channel only with a tested combination of boards, wiring, clocks and sampling phase. Neither four nor zero has been qualified across both MCU families or under full concurrent application load.

## What changes with the patch

Allocate when the patch changes. Group all channels sent by the same board into one contiguous turn. Keep a stable order and tell listeners where each logical stream landed. A always owns the frame number and continues immediately into its audio. Count the return from the last sender to A. Listening alone costs no bits. Keep the approved layout fixed until all affected participants agree to a new one. The trials stop between grants. A seamless live map change remains untested.

One frame contains **256 wire bits every 20.833 µs** at 48 kHz. A 16-bit number takes **1.302 µs**. If A is the only sender there are no handoffs. Otherwise the number of handoffs is the number of distinct senders including A. With a uniform margin of `g` blank clocks, the packing limit is `floor((240 − g × handoffs) / 16)` mono streams. Each stereo pair consumes two. Count all recurring control and message traffic against the same budget.

| Senders including A | Zero blank bits | One blank bit | Two blank bits | Four blank bits |
|---:|---:|---:|---:|---:|
| 1 | 15 | 15 | 15 | 15 |
| 2 | 15 | 14 | 14 | 14 |
| 3 | 15 | 14 | 14 | 14 |
| 4 | 15 | 14 | 14 | 14 |
| 5 | 15 | 14 | 14 | 13 |
| 8 | 15 | 14 | 14 | 13 |

In the three-writer case, giving up one mono channel buys 16 bits across the whole circle. They can be divided 5/5/6. With Jill’s four equal blank clocks at each change, **four bits remain**. The test drives those four as part of the last turn, keeping the return gap exactly four bits. One or two blank clocks recover some control space but no complete audio channel here.

The [simulator](allocate.js) covers 1–16 participants and 0–16 blank bits. Its allocation is a capacity estimate. The YDs accepted a small [table of maps](grouped.hpp) in one common firmware. The follower's first possible data bit is 48. A with two PCM16 channels covers bits 0–47 including sync. Earlier follower starts require a different PIO window or extra reserved space after A. A map that exceeds the budget leaves the last fitting map visible.

### Positions actually exercised with 16-bit data sync

Bit ranges include both endpoints. A always sends the number at 0–15. The order of B and C is fixed in each of these grants. For order ACB, exchange the two follower names in the table.

| Split in turn order | A audio | First follower | Last follower audio | Driven test | Blanks |
|---|---|---|---|---|---|
| 6/4/4 | 16–111 | 116–179 | 184–247 | 248–251 | 112–115, 180–183, 252–255 |
| 2/6/6 | 16–47 | 52–147 | 152–247 | 248–251 | 48–51, 148–151, 252–255 |
| 5/5/5 | 16–95 | 96–175 | 176–255 | — | — |

The five **setup** frames still have the R39 full-width proposal, three positive votes and commit. Each session gets a new ID. Data uses a 16-bit number derived from the session and increments modulo 65,536. It wraps every 1.36533 seconds. This is a local continuity check within a finite grant. After a mismatch B and C individually park until a fresh grant. A wrapping counter alone cannot distinguish sessions, stale maps or a reboot.

## Reference sweep with the original 32-bit number

With 32 bits for the number, these are the maximum whole channel counts for three writers with equal gaps. In the [R81L sweep](results/stream.tar.xz) all six nonzero gaps passed 576,000 consecutive frames on GP4 each. The reference with no blank clocks passed on separate lanes and then on GP4 in R81A (GP1166). B and C exchange turns every frame in the 32-bit profiles. Each shared run therefore exercises all six directions and the frame boundary.

| Blank bits at each change | Mono PCM16 | Spare bits driven in the test | Shared ID |
|---:|---:|---:|---|
| 32 | 8 | 0 | GP1100 |
| 16 | 11 | 0 | GP1101 |
| 8 | 12 | 8 | GP1102 |
| 4 | 13 | 4 | GP1103 |
| 2 | 13 | 10 | GP1304 |
| 1 | 13 | 13 | GP1505 |
| 0 | 14 | 0 | GP1166 |

## How we tested

One [SRAM firmware](../r39/bench.cpp) selects A/B/C by verified strap and UID. Only the three YD RP2040s ran it. A clocks GP8/9. Rehearsals use GP4/5/6 separately, then each board alone drives GP4 for the direction, pad and two-way pull checks in the [review](REVIEW.md). Only after all twelve isolated checks can the three use GP4 in turn. No other data wires were joined. Speakers, microphones, SD, PSRAM, the codec pins and the isolated RP2350 stayed out of this round.

* **Numbers and payload.** [The two DMA rings](stream.hpp) hold 128 frames each, 8 KiB TX and 16 KiB RX. A refreshes every number. Each follower loads the next expected number plus a zero filler, 207 and 13 words of data/enable pairs for bits 48–255. OUT ISR consumes the filler and resets the previous comparison. The shorter header changes the follower bit count from 31 to 15 and the delay count from 13 to 29. The five-tick adjustment from R72 stays in place. At bit 255 the follower loops straight to the next FS after loading the two words, avoiding a missed FS at wrap.
* **Duration.** Each long grant runs for 576,000 consecutive frames with an independent finite clock count. Each board checks every occupied bit and tracks DMA backlog. The test payload repeats a 16-frame pattern of channel-specific sample words. The sync number changes on every frame. This measures continuous transport and verification with bounded RAM. It does not exercise simultaneous synthesis, storage, live USB audio or full patch load.
* **Evidence.** Each archive contains manifests, three receiver dumps and direction traces. For sustained tests the dumps cover the first 12 data frames plus setup. Firmware counters cover the whole run. [Independent replay](loads.py) checks identities of the images, status, consent, exact fields, first and last numbers, timing, PIO debug flags and the initial enable schedule. The expected terminal clock stall on A is PIO0 SM2 TXSTALL. The remaining PIO debug flags must be clear. Backlog reaching 124 ends a run.
* **Command timing.** [Dedicated marker trials](markers.hpp) keep the same instruction delays and branches but route each enable command to a driven logic level on its own wire. A 32-bit test header and alternating ABC/ACB make all six changes observable. In this mode only, a follower checks FS in place of data. Each board samples the three pins and both clocks on its own time base at nominal 120 MHz. Each interval uses the falling edge of the old pulse and rising edge of the new one on the **same observer**. A 12-frame burst has 35 changes, including 11 returns to A. The three observers see the same events.
* **Limits.** One PIO output pulse lasts five ticks. Adjacent bits can therefore have a positive release interval even with zero full blank clocks. Allow one sampled tick per edge, or ±16.67 ns per interval. That uncertainty does not include physical turn-off, line loading or propagation. Static pulls and digital data cannot rule out coincident drive within a bit. Another cable, clock, board mix, MCU or output setting needs its own assessment. A fixed-output codec on its own lane does not take a turn on GP4.

## Failures and changes

1. **Startup.** In the [first streaming pilot](results/early-stop.txt) both followers saw an empty chained DMA count before its trigger. The runner released before the first full frame. The clock-loss count is now evaluated after a complete frame. A separate 1.5 s deadline covers initial arming. In the [next pilot](results/seed.txt) firmware verified 12,000 frames per board, but the host predicted a different sample at frame eight because it added overlapping seed fields. Matching the encoder’s bitwise OR fixed the decoder. Both pilots are retained.
2. **Trigger.** The [first marker capture](results/trigger.tar.xz) on A started with FS high one sample before BCLK fell. The decoder now recognizes exactly this single idle lead sample and still requires all 3,072 BCLK periods, the correct FS count and every scheduled pulse. The marker minimum must exceed two ticks for the runner to proceed.
3. **Shared interruption.** GP1107 passed with 6/4/4. In [GP1118](results/withdrawal.tar.xz) with 2/6/6 and four blank bits, all three boards accepted 3,285 frames. In frame index 3,285 their main readers agreed on the sync and A’s audio, then saw 0000 at C’s bits 52–55 instead of 1001. All three stopped. The interrupted capture lacks completed checksums. The runner returned the bench to silent idle at 21:56:33 UTC, epoch 9065, before any shared zero test. [Three separate-wire replays](results/repro.tar.xz), including the exact session ID, then passed all 576,000 frames each.
4. **Sampling phase.** The comparator had been taking sync three ticks after the observed high, while the independent RX took it four ticks after. The revised firmware moves the comparator to the same phase as RX. A [passive PIO0 reader](early.hpp) on B and C samples one tick earlier and compares that number separately, using a 4 KiB DMA ring. Its readings cannot grant or revoke a turn. On error the fixture also saves the transmitter PC, DMA remainder and X/Y registers. The failed run predated those diagnostics. The mismatch is consistent with a follower parking, but its cause is unconfirmed.
5. **Pad rate.** The [first R81A qualification](results/pad-rate.txt) stopped on the inherited R39 pad-sampling rate limit, before sharing. A’s three windows started at estimated bits 63.63, 382.84 and 703.63. The reader took 2.8414 samples/bit, faster than the 2.8 upper limit. The [firmware-specific calibration](REVIEW.md#sustained-follow-up) adds independent absolute window checks. A [fresh isolated run](results/pad-check.txt) passed all twelve checks with the new limits. The negative tests still reject these data with the old limits and reject displaced windows with the new ones.
6. **Host interruption.** A [later process](results/host-stop.txt) exited with status 143 during the separate SP1029 run. No shared turn had begun. The cause of the host interruption is unknown. All three bridges were still enabled. With exclusive probe and port access restored, the [recovery](results/recover.txt) closed the bridges and verified silent workbench firmware, GP4–9 enables clear, slot 0 and all UART bridges off at 22:07:27 UTC. This incomplete run contributes no measurements.

## Build, replay and allocation checks

Run `bash r81/check.sh` from the lab root with the Pico SDK, Arm toolchain, GCC, Python and Node. It builds for both targets, pins each physical trial to its RP2040 binary, recomputes the successful runs from their archives and checks that the interrupted GP1118 record remains a failure. The [no-heap allocator](allocate.hpp) takes counts in turn order and a gap in bits. It accepts a minimum follower position for a particular encoder, reports spare space and only updates a fitting map. The compiler checks the three 16-bit fixture maps against that allocator. The fixture still accepts only its approved maps.

The [native checks](allocator.cpp) enumerate all 69,632 three-board requests with zero to fifteen samples per sender and zero to sixteen blank bits. The [browser checks](allocator.test.js) include balanced layouts for one through sixteen participants. The [DMA test](continuous.cpp) reconstructs data and enables for each profile, checks 576,000 numbers per layout on split and shared models and rejects a corrupt number and ring overrun. [Offline negative tests](test_loads.py) also modify timing, counter and pad records. Use `python3 -B host/site.py` and `/opt/browser-venv/bin/python -Bu r81/browser.py` to refresh and verify both workbench copies.

| Firmware | RP2040 text / data / BSS in bytes | RP2350 Arm text / data / BSS | RP2040 binary SHA-256 prefix |
|---|---:|---:|---|
| R81L · 32-bit sweep | 35,484 / 160 / 174,512 | 31,920 / 120 / 174,048 | `53769e9ca6da` |
| R81D · 16-bit pilot and timing | 37,180 / 160 / 174,512 | 33,672 / 120 / 174,048 | `8be8bb2541ff` |
| R81A · matched sampling | 39,644 / 160 / 178,644 | 36,104 / 120 / 178,180 | `d9133a30b11d` |

The SRAM images include four large diagnostic records. The BSS is for the measuring fixture. These builds do not replace the two Switchback demos. Each target builds one image for all three roles. Nothing here qualifies the RP2350 electrically.

Each [archive](results/) stores one directory per test ID. `manifest.json` holds the phases, counters and release checks. `A`, `B` and `C` are raw SRAM dumps. In [the decoded file](results/loads.json), `runs` contains the 32-bit sweep and qualified retests, `previous` keeps the earlier complete measurements separately and `interruption` preserves the first mismatch. Marker `handoffs` give direction, next bit index and interval in ticks. The corresponding `pulses` give the four edge sample indices. Data prefixes list bit offset, width, owner and values from all three receivers. Field zero is sync even when its width equals PCM16.


## Release

At [22:13:48 UTC on 20 December 2026](results/aligned.txt), the final run returned all three YDs to the unchanged silent workbench `01604f693d9d`. Each 49,152-byte flash check matched. The heartbeats advanced, SWD verified GP4–9 output enables clear, and GP18–20 and the PIOs were idle. C enumerated the two hubs, audio device, Studio and APC. A remained absent from PC USB. The probe was on slot 0 with all UART bridges off at epoch 9575. The probe’s cumulative UART error counts changed from 9/52/33 to 9/59/40 over R81. Overflow counts stayed at 13/1/0. These counters belong to the probe links and are distinct from the TDM comparisons.
