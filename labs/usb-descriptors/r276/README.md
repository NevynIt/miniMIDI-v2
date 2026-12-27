# R276 · FW-Q03 · USB under load

[Explore the captured run](https://ai.dweomyr.it/minimidi/usb-descriptors/q03/) · [Import profile](profile.json) · [Handback](results/handback.txt)

**Measured pass for a finite non-audio composite on Alpha.** The same USB device profile completed two enumerations. Every one of 30,000 digital blocks met its deadline. This does not qualify USB audio, a live instrument, strict timing or endpoint reset recovery. An explicit reset/clear-halt attempt stopped early. See the failure record below.

## Import and reproduce offline

Use labs/usb-descriptors/r276 at REVISION or /mnt/data/Firmware/R276. R284 imports profile.json schema miniMIDI.usb-device/1. Check strict=false, iso=false, mhz=144, rate=48000, frames=32 and the binary, trace and host SHA-256 fields before using the profile. Treat the observed maxima as regression stimuli only. Do not subtract them from an admission budget. Keep the scenarios with reconnect and the failed recovery path distinct.

Run from the staged folder with the pinned sibling providers.

```sh
sha256sum --quiet -c SHA256SUMS
bash check.sh
node browser.cjs
```

For a portable evidence-only replay, python3 -B report.py verifies the captured files and recreates the profile and offline trace.html. No controller, audio or bench required. check.sh also rebuilds the exact SRAM binary and diffs outputs. browser.cjs uses Playwright, muted Chromium, optional CHROMIUM and the running lab on 8111. Tested on the serving origin, including the container address. The external URL returned the expected Access redirect. The physical scripts are a historical record guarded by an expired reservation. No hardware replay is part of acceptance replay.

## Workload and outcome

Alpha WeAct RP2350B M33 Core 0, PLL checked at nominal 144 MHz. Core 1 held in debug. TinyUSB full-speed device CAFE:4276. Four bidirectional USB MIDI 1.0 cables on one bulk pair, one CDC ACM echo, and a synthetic read-only 128 × 512-byte mass-storage device. No backing store or card. Separate USB audio profile deliberately unselected. R84, R122 and R143 informed the native echo, CDC and timing checks. Earlier audio evidence cannot qualify this configuration.

A 20 s run, plus 300 ms initial disconnect, used two independent libusb clients in sequence on the same PC. Device pull-up off at 9.4 s, back on at 10.0 s. Addresses 89 and 90 on 5-1. Each client verified the UID, descriptors and every response. Three concurrent lanes per attachment for 4.8 s. MIDI exchanged 16 event packets per transaction, four per cable, with sequence-dependent note values. CDC exchanged 64-byte binary frames. Both paused 1 ms after each response. MSC sent back-to-back SCSI READ(10) for four sectors and checked bytes, tag, status and residue. No audio endpoint.

| Checked by host | First | Second |
|---|---:|---:|
| MIDI messages echoed | 51,968 | 51,776 |
| CDC bytes echoed | 208,000 | 207,104 |
| 2 KiB reads | 2,003 | 2,003 |
| Median MIDI round trip, µs | 418.863 | 424.103 |
| Median CDC round trip, µs | 421.348 | 426.497 |
| Median read round trip, µs | 2384.101 | 2384.282 |

Host monotonic times include OS scheduling, transfer and verification. The device saw 8,271,872 MSC bytes, 67,584 beyond the explicit checks from enumeration/OS probes. Two mounts. Zero final application errors or failed host checks. No system-wide USB operation. Only the ephemeral interfaces were claimed.

## Cost and jitter

R271 peak case 20 with R234 Pulse, four ordered attacks, one voice, 32 frames at 48 kHz. Reset state, level 2048 and gate 1 for every independent release. Checked all 960,000 sink words against 16 zeros then 16 values of 3000 per block. The test stresses coexistence. USB notes do not control this known-answer sink. R209 windows use synthetic 32-frame sequence labels per accepted batch, without physical timestamp reconstruction.

Core-clock SysTick samples use 24-bit subtraction. The main loop accumulates deltas, assuming no lapse over 116.5 ms. 100 bins of nominally 200 ms, 300 blocks per bin. Timing is in cycles, division by 144 gives µs. Jitter below is the spread of **bin maxima**, not an event percentile. The counter and bracket overheads remain included.

| Metric | Min peak | Median peak | Max peak | Spread |
|---|---:|---:|---:|---:|
| USB interrupt body |0|1436|1438|1438|
| Service call including preemption |168|9720|16793|16625|
| Service start gap |15991|16623.5|19268|3277|
| Pulse call |1492|2981.5|3475|1983|
| Release to start |79|3306.5|15466|15387|
| Release through sink check |1966|5938|18004|16038|

Worst observed finish 125.03 µs of 666.67 µs. Longest service gap 133.81 µs. 127,909 IRQs and 226,165 service calls. USB IRQ body plus task cost averaged 11.54% across the run, 21.23% over the 50 bins containing all three streams, peaking at 22.21% for one bin. Mixed bins include partial edges. Task totals subtract nested measured IRQ bodies. Percentages exclude other work, setup, polling between calls and interrupt overhead outside the brackets. They are **not available CPU guarantees**. Core 1 competition, DMA stress, multicore scheduling, USB audio lead, repeated fault recovery, independent clock calibration and WCET are unqualified.

## Failure record and handback

- An initial 23 s cutoff occurred before attachment. TIMER0 pauses while the peer is halted (DBGPAUSE 7). The measured image uses Core 0 SysTick without altering TIMER0.
- The initial libusb context missed hotplug despite two device mounts. The final client opens a fresh process for each enumeration.
- An optional MSC bulk reset followed by clear-halt halted at the common debugger breakpoint after 2.106 s. The host received a USB error. The precise firmware branch was not captured. The passing run used ordinary enumeration without those extra recovery requests. Do not certify clear-halt.
- A preliminary client misclassified the CDC zero-length terminator as a failure. The final client checked 3249 and 3235 such packets separately. Preliminary logs and traces remain in results/ and are excluded from final statistics.

Only Alpha ran the temporary USB code. UID and SWD routes verified through the R271 probe procedure on both sides. A 5-1 P2 A1257247063E2178, C 3-1 P4 50447350C057631C, probe 7-1 50444668805F701C. Four SRAM code slices matched the installed R110 ELF. Both cores paused, active DMA excluded, a temporary 48 KiB window inside the stopped player's BSS and 4 KiB R271 scratch preserved in memory. Only the USB controller was reinitialized. No target reset, flash operation, probe update, B/D, card, host-mode activation, speaker or microphone. R110 was already configured in mode 4. The overlay never services its PIO host. Restored SRAM and thread state, original vectors, IRQ enables and disabled SysTick with reload. Reconnected the original USB device. R110 rev6 stopped, muted and both local outputs disabled. Charlie R95net USB pong. Peer resumed. Probe idle epoch 829, bridges disabled, SWD deselected and OE/pulls clear at 14:19:46 UTC. See results/run.log and handback.txt.
