# R42 · Delivering a sampler over three dedicated TDM lanes

[Live sector and fault replay](https://ai.dweomyr.it/minimidi/audio-buffers/?v=R42#r42) · [Control log](results/control.txt) · [Full log](results/full.txt) · [R42 timings](results/times.json) · [R41 and R73 timings](results/references.json)

**20 December 2026, three physical YD-RP2040 boards.** A delivered the exact R41 sampler to B in **19.39220 s** across the two data segments. C independently checked every packet. An audit after the test matched all **1,458,176 bytes**, all six trial markers and both peers’ original flash spans. B returned to the original voice after a deliberate application stall. A second authorization launched the sampler successfully and it stayed confirmed on reset. All sound checks were digital. The speakers and microphones stayed off.

## Comparison for Stack Boot and R44

| Host elapsed | R42 TDM | R73 direct UART | R41 I²C |
|---|---:|---:|---:|
| First 352 sectors | 19,256.96 ms | 141,198.64 ms | 178,813.71 ms |
| B reset to v1 | 63.11 ms | 52.01 ms | 62.29 ms |
| Denied sector 352 | 19.24 ms | 365.41 ms | 506.99 ms |
| Check saved prefix | 1,579.67 ms | 1,487.49 ms | 1,506.87 ms |
| Last four sectors | 135.24 ms | 1,519.33 ms | 2,043.74 ms |
| **Two transfer segments** | **19.39220 s** | **142.71797 s** | **180.85745 s** |
| Useful KiB/s | 73.43 | 9.98 | 7.87 |
| First digest | 1,579.47 ms | 1,504.03 ms | 1,542.75 ms |
| Stalled trial to v1 | 3,054.14 ms | 3,080.51 ms | 2,997.75 ms |
| Second digest | 1,579.29 ms | 1,504.81 ms | 1,542.63 ms |
| Launch to confirmation | 1,761.02 ms | 1,681.50 ms | 1,677.21 ms |
| Confirmed reboot | 1,740.92 ms | 1,676.26 ms | 1,686.47 ms |

All three used the same B slot image, 356 sectors of 4,096 bytes and the same occupied staging window. The two measured transfer segments include commands, flash writes, receipts and interleaved C checks. They exclude the planned interruption, denied write, prefix and full digest checks, boot attempts, provisioning, independent audit and restoration. R41 excludes a host outage. R73 uses its successful run. Boot measurements end at the first valid status and include polling.

The TDM run took 86.4% less transfer time than R73 and 89.3% less than R41. Pacing matters. R41 waits 90 ms for every sector before polling, R73 sends directly from the PC at 115,200 baud, and R42 waits for both ready pins. The R42 controller also logs each receipt to the host. A single run per configuration cannot establish a general bus speed ratio.

**Use acknowledged TDM bursts for bulk loading during a maintenance window.** Keep management and approval separate. Use the same slot writer, digest, journal and boot policy across transports. Reserve time for flash and validation before shortening transport timeouts.

* A spent 1,472.174 ms in request encoding, DMA and loopback across the accepted sectors. At nominal clock rate the 60,876 request frames alone occupy 1,268.25 ms.
* Another 13,728.922 ms elapsed from the end of those requests through readiness and receipt capture. This includes decoding, flash erase, program and readback. No separate flash timer was used. The remaining 4,191.104 ms includes command handling, source generation, UART logging, polling C and host overhead.
* The [pre-run sector map](results/occupancy.json) shows data in sectors 0–197 and 240–254. Those 213 commands took 55.93–79.00 ms, median 70.65 ms. The 143 blank sectors took 29.15–30.12 ms, median 29.50 ms. R73 medians were 417.10 and 375.90 ms. R41’s fixed wait obscures this difference. Test on occupied sectors when setting deadlines. These observations give no upper bound for a different flash part.

## What crossed the wires

[One resident](main.cpp) runs on all three YDs and both profiles. The executable is 29,020 bytes with 26,280 bytes BSS and an 8 KiB configured stack. Its SHA-256 is `3672ffa5eb1cff2305f1197a9268205b37c8332bfded8b6ea2d692471513d454`. The 49,152-byte provisioning spans differ only in a profile word at 0x7ffc and source or fallback data. The resident checks the straps and UIDs, plus B’s flash part. A holds the first 16 KiB of the sampler and generates the PCM bank with R41’s integer code. B receives every bank byte. The host checks the same generator against the pinned file.

| Wire | Assignment |
|---|---|
| GP2/3 | A controls I²C1 at 100 kHz for identification, offer, resume, digest, activation, reset and application status. B uses 0x31 and C uses 0x32. |
| GP4 | A sends a page or sector. During receipt clocks A sends zeros. |
| GP5 and GP6 | B and C each raise their own lane when ready, then transmit simultaneous, separate receipts. |
| GP8/9 | Only A supplies BCLK and frame sync. 120 MHz system clock, nominal 12.288 MHz BCLK, 48 kHz frames of eight 32-bit words. |

The [transport](wire.cpp) reuses the [Probe Hub PIO](../../probe-hub/experiments/transport.pio) and [role table](../../probe-hub/src/yd_bench.hpp). PIO1 and four DMA channels are reserved. A checks its own stream. B and C receive GP4 independently. After 100 µs without another DMA word they validate the burst. Both hold their dedicated ready output for at most 180 ms waiting for reply clocks. A allows 210 ms for both and waits 250 µs after receipt capture. This uses private wires with paused clocks. It would conflict with continuous audio or shared drivers.

The [frame codec](wire.hpp) puts kind, route, frame count and ordinal in word 0. Word 1 repeats the packet sequence and byte count. Six more words carry 24 bytes, copied in little-endian word order and shifted MSB first. A 518-byte R40 page takes 22 frames. A 4,103-byte R41 packet takes 171. Every receipt takes two frames and binds the sender, sequence, destination, observed word count, request checksum and result. The request keeps the original CRC16. The decoder also checks every ordinal and zero padding. C validates the incoming packet and reports SEEN. B alone verifies and commits flash. An offer, page or activation addressed to C was refused.

The [raw log](results/full.txt) writes each attempt as follows. Elapsed times come from A’s timer starting before encoding. The two flags report successful local loopback and both ready pins.

```text
TDM command @sequence destination attempt sentWords Bwords Cwords Bresult|Cresult|dataUs receiptUs fault loop ready
TDM BD000 @8 1 1 1368 1368 1368 ACK|SEEN|4192 59689 0 1 1
```

## Control first, then the pinned sampler

The [adapters](prepare.py) use Stack Boot at `01861f2a89bc` for the R40 v1/v2 binaries, R41 control exercise and full loader, sampler and physical test. R73 timings come from `a917680e32aa`. Generated files stay in the local build tree. Incoming page and sector writes on I²C are disabled in the resident. The host sent commands only. A supplied every payload byte. The original sampler still answers I²C directly.

1. **R40 control.** The 4,096-byte v2 digest is `483193d67c806e0e281377d9d5ca9012a8fdded3794db3ddb6ca2a0089cf42da`. In 69 physical attempts both peers counted exactly the transmitted words. One missing frame, a repeated frame in place of its successor, one flipped payload bit and a clock cut after 29 words produced MISSING, FRAME, CRC and CUT on both receivers. Each fresh attempt with the same sequence returned ACK. A deliberately ignored positive receipts on two pages. B returned DUP and VERIFIED DUP after comparing flash. Suppressing all three receipts exhausted the attempt limit and the old app survived. See [attempts](results/control.json).
2. **Control recovery.** Restarting A, resetting B during staging and denying activation each left v1 available. A deliberately stalled v2 rolled back in 910.37 ms. A healthy v2 confirmed in 97.58 ms and survived reset. The note 60 mapping changed from 130.8 to 65.4 Hz. Readback matched v2 and the five expected journal records.
3. **Full transfer.** The sampler SHA-256 is `83d4320aabc4bf722ee8baa492a3e69e204ccc6e4629f473ac4afe80848e0934`. B’s slot occupies offsets 0x10000–0x173fff. There were 356 unique ACKs, one deliberately denied B write and one rejected C write. All 358 requests matched both receivers’ counts, giving 61,218 request frames plus 716 simultaneous receipt frame times. Zero unexpected missing frames, automatic data retries or failed loopbacks. C also answered 29 identity checks.
4. **Late interruption.** After sectors 0–351, BR reset B. BD352 returned DENIED. BP verified the saved 1,441,792-byte prefix and returned RESUMED 352. The next BD352 returned ACK. BH verified the complete image at 22.77993 s from the start of identity checks.
5. **Application recovery.** BF authorized the deliberate stall at sampler main. The watchdog returned B to v1 with ROLLBACK_WDT. A new BH and explicit BG confirmed the same bytes at 29.19035 s. BM and BN each rendered four chords of four voices. Roots 48 and 60 returned `6b8e2237` and `604f4e8d` before and after a confirmed BR reset. BB then returned LOCKED. Across the four boots 0, 110, 62 and 62 status polls found B unavailable. These were expected management misses while B restarted.
6. **Independent audit and handback.** Only A’s UART bridge was open for the two exercises. SWD provisioned the fixture, read the results after the trials and restored the bench. No B USB or SWD rescue. The post-test comparison matched every slot byte and journal pages 41, 51, 73, 42, 52, 64 in hex. The runner restored the original B window, read it back in full and removed its temporary copy. At 19:26:25 UTC all three silent workbench images matched revision `01604f693d9d` with advancing heartbeats, GP4–9 output enables clear, GP18–20 and PIO idle, six C mounts and all bridges off at slot 0, epoch 7349. UART errors ended at 7/47/32, up one on A across the control. No increase during the full transfer. Overflow counters stayed at 13/1/0.

## Reproduce offline

Use the linked miniMIDI clone with the two Stack Boot commits, Pico SDK `bddd20f928ce`, Arm GNU 12.2.1, Ninja, g++ and Python 3. Run from `labs/audio-buffers`.

```sh
bash r42/build.sh
python3 -B r42/check.py
python3 -B host/site.py
/opt/browser-venv/bin/python -Bu r42/browser.py
```

The build checks both request sizes, every shorter word count, a flipped bit per word, all receipt bits and padding. It regenerates all six provisioning spans. The checker recomputes expected flash layouts and compares the transcripts to the pinned images and timing exports. The browser test uses the running port 8104 server and the standalone build. Start `python3 -B host/site.py serve` only if no instance already serves the workbench.

The supervised [bench runner](bench.py) is scoped to the closed R42 claim. Its two recorded invocations used `--assigned 969e409454a7 control` followed by `--assigned 969e409454a7 full` after probe discovery and silent preflight. It refuses an inactive assignment. Use the [shared bench procedure](../../environment/BENCH.md) on any future authorized turn.

**Limits for integration.** This is a supervised RP2040 maintenance fixture. The PC queues commands through A. There is one fixed resume point and one small fallback. The host exercise can request up to three sector attempts, while A itself can retry a data burst twice. Give R44 one retry budget across both layers. Never automatically repeat activation. No power cut, post-confirmation crash, live audio coexistence, sender authentication, RP2350 execution or computer-free operation was tested. Keep the portable framing and separate the board-specific flash layout, clock setup and vector handoff when integrating the second target.
