# R123 · A quartet on the wired R9

Two browser-directed performances completed, each 16 seconds long. During
a separate take Charlie stopped driving GP5. Bravo and Alpha finished the
phrase. The same dry checksum covered every 48 kHz stereo frame in both
performances, the withdrawal and an independent dry run. The tested build
plays a fixed score. The travel APC player was restored on all four boards.

[Try the local rehearsal](https://ai.dweomyr.it/minimidi/stack-boot/r144.html) ·
[Protocol and control path](../r144/README.md) · [Image hashes](results/SHA256SUMS)

## What ran where

- Alpha RP2350B ran the APC Live Reed with its sample attacks, local monitor,
  R117 rack, R119 mixer, R104 client and the triangle voice for Delta's notes.
  Scripted D minor and D minor seventh alternate every four seconds. The
  first 3.75 s sustain starts at block 100. Only held keys feed a newly
  enabled octave. No elapsed attack is replayed.
- Bravo RP2040 returned octave PCM on GP6. Charlie RP2040 returned wet stereo
  echo on GP5. R109 1b4f3c53da26 supplies the fixed transport, PIO1 and
  four DMA channels per board. A, B and C ran from SRAM at 120 MHz.
  Alpha used bus.init(true) with the high+4 change only on its GP5 receiver.
  Alpha drives GP4 and clocks GP8/9. One block is 48 stereo frames. The
  returns align with the local dry path after three blocks.
- Delta RP2040 ran Vote144, composing next-bar notes via 100 kHz I²C on
  GP2/3. It voted on edits and answered R104 note jobs independently.
  Generation 0x636dc981 stayed bound through all six final tests. Delta's
  contribution to the monitor was synthesized on Alpha. No Delta PCM,
  R126 mix analysis or mid-song Delta reboot was used. D has job counters,
  no per-job CPU timing in this build.
- A setup script checked identities and generations and armed B, C then A
  over service consoles. Muted Playwright operated the private browser
  through Alpha alone. The arm started a bounded take, including its initial
  dry chord. Browser actions edited the parts, room and monitor. This used
  neither hand-played keys nor a connected APC. The public WebAssembly
  rehearsal runs in its tab, with no board endpoint or hardware capture.

## Evidence

[12310](results/12310.txt) added Bravo at block 606. While three keys were
held, all four agreed to add Charlie and Delta with Long at 1056. The stale
base was rejected. Cutting Charlie's return and vote **at Alpha** left the
received bit mask at 11 (A, B, D) of required 15. Revision 3 held. Dry only
overrode the monitor. Restoring the return and asking again reached Short
at 2237 with all votes. The applied change targets were set 96 blocks ahead.
The browser checked every solo. After closing the page, the block count
advanced 456 and the monitor checksum changed. [12315](results/12315.txt)
repeated the performance and advanced 459 blocks after close.

| Take | Alpha blocks | Bravo work | Charlie work | D accepted jobs | Solo peaks A / B / C / D |
|---|---:|---:|---:|---:|---|
| 12310 | 16000 | 15394 | 14944 | 8 | 3746 / 6712 / 1688 / 4038 |
| 12315 | 16000 | 15345 | 14895 | 8 | 3746 / 6712 / 3053 / 4038 |

Solo peaks are maxima only during selection. D job deltas are from the
independent UART service after clocks stopped. An accepted answer may be
superseded by an edit or fall beyond the take. A peak in Delta solo also
confirms rendering. Browser closure was checked by a separate Alpha read
about 450 ms later. The host stayed connected.

[12311](results/12311.txt) exercised actual lane withdrawal. The scripted
Alpha console requested all parts, then a service abort stopped **only C**
during sustain at 2,989 blocks. Its reported output-enable mask changed
from hex 20 to zero. Valid C blocks stopped at 2,210. Bravo reached 15,221
valid blocks. The attempted Long edit missed C's vote and stayed on revision
2. The operator script selected dry for the last 12,532 blocks. No physical
unplug, fault on the power rail or automatic mid-take C rejoin was tested.
The next take rearmed all three transport endpoints.

[12312](results/12312.txt) kept the default dry allocation. Its entire
monitor and dry checksums both equal 8c297529, also the dry value in
12310, 12311, 12315 and both native builds. This is a rolling 32-bit
FNV-style checksum over 768,000 stereo frames per take. No physical PCM was
retained. [12313](results/12313.txt) and [12314](results/12314.txt) reused
request 1 across takes. Both received all votes and reached revision 2.

Across those six tests Alpha and Bravo each processed 69,600 blocks and
Charlie 56,589. Peak service and peak age including backlog were 688, 611
and 600 µs respectively. Every service finished within 750 µs and every
age stayed below 1 ms. There were no late publications, PIO flags,
transport rejects, dry errors or main clips.
These are observed bounds for this phrase. R117 admission costs remain
model inputs. There is no general full-player timing guarantee. The final
Q line reads panic after the normal end-of-take silence. See the R144 Q
decoder for the pre-stop states and the independent post-stop counters.

## Earlier failures retained

- [12301](results/12301.txt) used the original R144 mixer. Alpha reached
  1,104 µs service, 56 late publications and stopped at block 64. Both
  followers stopped after clock loss. Do not use that Alpha image.
- [12302](results/12302.txt) cut unused strips. [12303](results/12303.txt)
  exposed a retained cue ID. Resetting the cue at arm restores the first
  vote. [12304](results/12304.txt) passed, with a Playwright close warning.
  The test now drains its final read before closing. [12305](results/12305.txt)
  and [12306–08](results/12306-08.txt) checked abort, dry and request reuse.
- [12309](results/12309.txt) had one age of 1,010 µs despite zero late
  publications. The final build enumerates active voices once per block,
  specializes the fixed Reed strip and defers status reads until after DMA
  service. Panic remains immediate. This specialization accepts only the
  score's offset-zero strip 2 events. Keep it separate from the travel player.

## Offline reproduction and private build

Run from labs/stack-boot/r123 in the shared clone with the R144 tools.

```sh
python3 -B verify.py
bash lean.sh
(cd ../r144 && bash wasm.sh && node check.cjs)
```

lean.sh builds the four images and checks SHA-256 against the files used
on R9. The original host mixer and specialized host mixer must both pass
the regression, match eight state and mix checkpoints and produce the same
16-second dry checksum. [Sizes and hashes](../r144/results/arm.txt) and
[muted browser widths](results/browser.txt) accompany the traces. Private
images contain identity gates. Keep off the public server. Delta's image
is **only** a resident application at 0x10010000, for the P3 UART updater.
The private archive contains the experiment, separate from the travel kit.

## Handback at 06:53 UTC on 22 December 2026

All four travel files from /mnt/data/miniMIDI-travel-20261222/R9 matched
the travel manifest. Exact port and UID checks continued through ROM.
Alpha 5-1 and Charlie 3-1 passed load and independent verify. Bravo P1
passed full 36,864-byte readback. P3 Vote144 entered its resident loader
and installed the travel Halo104 application. All 40,960 padded bytes
verified in 3.89 s. The new app replied with jobs, errors and OE zero.

R111 idle checks found R110 rev 6 at 144 MHz, Panic latched, flash bank
verified, stopped, zero held notes, tails, PCM peak or pending reads,
ISO mute set with mode, alternate, TX and RX zero. GP10–13 and GP18–21
remained inputs. USB scan completed without errors. Bravo R102B rev 2
was mounted as SIM, stopped and cleared. No physical APC was enumerated.
Charlie R95net answered ping. Probe firmware unchanged, self-test passed,
epoch 406, slot 0, bridges disabled, queue, pending, OE and pulls zero.
Cumulative UART errors ended at 4/1/9/0, up six on P3, with zero overflow.
Cause unisolated. No audio streams, microphone, SD, or PiZero access.
The USB sound card was released separately to Jill at 06:46 UTC.
No standalone travel score or cold power cycle was repeated at handback.
