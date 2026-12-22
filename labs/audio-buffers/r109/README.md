# R109 · Three fixed lanes on wired R9

[Play the withdrawals](https://ai.dweomyr.it/minimidi/audio-buffers/?v=R109#r109) · [Raw counters](results/) · [Packet layout](../r120/MAP.md)

**Pass at 120 MHz with the SRAM build and a separate GP5 sample point on Alpha.**
Across eight uninterrupted takes with that setting, each receiver accepted
206,000 blocks on each wire. The longest take ran for two minutes after
rebooting all three participants. This was a digital link test. The browser
uses the actual withdrawal times to gate the R120 music. There was no physical
speaker, microphone, USB audio stream or full instrument workload in the test.

## Integration for R122 and R123

Take `labs/audio-buffers/r120/pico.hpp` from `1b4f3c53da26` with the existing
R120 headers and PIO source. Call **`bus.init(true)` on Alpha**. This loads
a second five-instruction listener on PIO1 and samples GP5 four system ticks
after observing BCLK high. GP4 and GP6 keep three ticks. B and C can use
`bus.init()`. No packet, clock or sender change. Alpha now needs 14 of 32
PIO1 instruction words. B and C need 11. All use SM0–3 and DMA0–3 with
no transport IRQ. Keep the 120 MHz system clock and
`pico_set_binary_type(target copy_to_ram)` where it fits. R110's 144 MHz
travel player is a separate build. Requalify any clock, placement or harness
change. The observed margins are specific to this stack.

Work on completed block k and publish k+3, a 144-frame hop. At 48 kHz one
block lasts 1 ms. The R02 YD baseline used 32 frames and +2, a 96-frame hop.
It missed 62 writes per stressed +1 take and none at +2. This experiment
keeps the +2 processing lead and measures a different load. R109 checked
the actual generated return against the input offset, numbered frames,
signed audio pairs, same-pitch MIDI, dense tags, forbidden zeros and block
checks on all three lanes, including each sender's own wire.

### Two-minute take 116

[Receiver records](results/116.txt) give counts per sender, peak microseconds
per receiver and the expected rolling digests. Each wire carried 5,760,000
frames. A alone generated GP8 and GP9. No publications were late, no block
missed its deadline, no PIO flags fired and no input was rejected.

| Receiver | GP4 A valid | GP6 B valid | GP5 C valid | Service µs | Age µs | Masked copy µs | DMA spread, words |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Alpha | 120000 | 120000 | 120000 | 392 | 394 | 11 | 1 |
| Bravo | 120000 | 120000 | 120000 | 558 | 558 | 13 | 0 |
| Charlie | 120000 | 120000 | 120000 | 619 | 622 | 13 | 1 |

The elapsed local timers between first and last dispatch were 119,998,999,
120,000,678 and 120,000,755 µs. The approximately 14 and 15 ppm relative
timer differences did not change the received frame numbers. DMA spread
compares sequential word counters within one receiver. It does not measure
electrical skew. Service includes verification and publication. Halo polling
runs outside this callback. The worst single poll in take 116 took 22 µs.
Keep the 750 µs target and reject age ≥1,000 µs, a copy ≥50 µs, any missing
block, rejected tag or PIO error. Recheck with the actual USB and worker
loads. Charlie had 131 µs left to the service target in this fixture.

A polled the installed Halo104 worker at 100 kHz on GP2/3 every 32 ms,
ending queries before shutdown. All 3,749 exchanges passed. In a separate
[16-second repeat](results/117.txt) A accepted one bind plus 498 answers.
Delta's own counter rose from 6,776 to 7,274 on the same boot with zero bad
requests and GP4–21 output enables clear. Delta stayed compute-only, with
no TDM transmission. There is no TDM reception measurement on D.

## Failure analysis

[Cold flash start](results/100.txt) cost 721 / 2,454 / 2,526 µs at worst on
A/B/C. B missed two publications and C three. Their first bad returns were
at block 3. Warm [idle](results/101.txt) and [loaded](results/102.txt)
runs avoided late writes but C exceeded a millisecond and GP5 at A still
failed 2 and 7 checks. The first failures had correct block numbers.
Running from SRAM eliminated the deadline failures even at the old sample
point. This is consistent with flash costs. There was no cache counter.

We then varied only the GP5 listener on Alpha in the same SRAM firmware.
A tick is about 8.33 ns. The bracketed delay on the PIO wait is one less
than the offset to the following IN instruction.

| Ticks after observed high | Takes | Bad C blocks at A | Total |
| ---: | --- | ---: | ---: |
| 2 | 110 | 2,000 | 2,000 |
| 3 | 105, 108 | 2 | 32,000 |
| 4 | 103, 104, 106, 107, 109, 115, 116, 117 | 0 | 206,000 |
| 5 | 111 | 139 | 2,000 |

All eight other paths stayed clean during this sweep. The tests had unequal
durations. These totals exclude deliberate withdrawals. The clean three-tick
take alone would have hidden the failure. Neither the timing sweep nor the
digital checks establish analog margins or a universal phase.

## Loss and recovery

- [Charlie withdrawn](results/112.txt) and [Bravo withdrawn](results/113.txt)
  each stopped after 700 complete blocks. Both remaining receivers rejected
  precisely the next 2,300 blocks from the absent writer. All other paths
  continued. The first partial block failed its check at number 700.
- [Alpha withdrawn](results/114.txt) stopped the clocks. Both followers
  exited through the 8 ms no-progress guard. All had 700 accepted blocks.
  The firmware reports state 3 for abort, 4 for clock loss, 2 for complete.
  Each panel reported the GP2–22 output-enable mask clear after each SRAM take.
- [Fresh arm](results/115.txt) passed 4,000 blocks on every path. A separate
  watchdog reboot of A/B/C preceded take 116. No claim of independent power cycling.

## Reproduce and inspect

From `labs/audio-buffers`, run `python3 -B r109/check.py` offline. It compiles
the native station reference and checks every clean lane's digest for the
actual take ID and duration, the precise failed paths and counts, timing
limits, Halo totals and phase table. `R109_PANEL=ON bash r120/arm.sh` builds
the qualified A/B/C images under `build/r109/arm`. Leave Delta unchanged.
The stock controls used `a651c54991da` with the default build option.

Only on a separately assigned panel, use the [console procedure](../r120/PANEL.md).
Read `panel` before arm and after release. At idle on A, `phase 4` selects
the default. Arm B and C with `arm 116 120000` and A last with
`arm 116 120000 load`. Use a fresh increasing ID after a previous take.
Read `stats` once idle. Logical A/B/C digests for 116 are
`beae9d77 / 9d27aad1 / 9a598811`. For withdrawals send `abort` to the chosen
writer 700 ms after A starts a 3,000-block loaded take. Use the recorded block
count as the reference for the cut.

## Handback · 22 December 2026, 06:23:56 UTC

The R111 travel archive passed SHA-256 checks. Restored Alpha R110 rev 6
and Charlie R95net by directed native ROM and verified 100% of each image.
Verified Bravo R102B rev 2 with full 36,864-byte padded SWD readback.
Rediscovered each full UID before writing. Kept the probe firmware and
Delta P3 resident and app unchanged. No PiZero access.

Alpha returned to its verified flash band with Panic latched. GP10–13
and GP18–21 output enables were zero. USB audio muted, alternate 0,
no RX or TX. The final 1,388 ms meter showed no nonzero PCM, notes, voices,
holds, pedal or refills. Bravo stopped and cleared. Charlie answered its USB
ping. Delta answered on P3 with its original boot and no bad requests.
All clients closed. Probe idle, SWD deselected, queue and pending zero,
four bridges off, output-enable and pull masks zero.
