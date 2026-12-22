# R111 · Independent R9 handoff

[One-page field card](field-card.pdf) · [Print from the lab](https://ai.dweomyr.it/minimidi/probe-hub/#r111) · [Measured results](results.json) · [Offline checks](verify.py)

**Frozen at 04:43 UTC / 05:43 Rome on 22 December 2026.** Leave the panel as it is. Alpha is stopped on the flash band with Panic latched. Release Shift and Stop All Clips, tap Play to unlock, then tap Play again to start. For the digital eight bars, use Shift + Record while stopped. **Use flash, the loaded SoundFont or Prepared Loop for a dependable demonstration.** Two Decent Sampler notes broke up during their long releases.

## What was installed

No firmware changed. The reference is `labs/apc-emulator` at `0bf26225b8b2`, especially `r110/PLAYER.md`, `r110/README.md`, `r110/results.json` and the rev 6 artifact from `73a793162773`. All full UIDs matched [the R9 inventory](../r131/README.md). Use the reassigned ports below, as the original bench table predates the swap.

| Board | Observed version and recovery |
| --- | --- |
| Alpha 5-1, P2 | WeAct RP2350B, APC Live R110 rev 6 at 144 MHz. CDC BOOTSEL, RP2350 ROM, scoped flash verify and normal reboot all passed. |
| Bravo P1 | R102B rev 2 over UART. Black hub MIDI simulator. Stopped and cleared. SWD recovery retained. |
| Charlie 3-1, P4 | R95net over native USB. No changes. Native recovery and SWD retained. |
| Delta P3 | Halo104 app on MM-RP2040-V1. Use only the resident P3 UART updater for any later authorized application. No USB, loader change or update session. |
| Probe 7-1 | Four-port protocol 2, build 1.1-four-3329c2b7dee9. Self-test passed before and after. |

Alpha’s pinned UF2 SHA-256 is `22d83b1a9e0b60880b12e18082690adf7970862cbcd2bef2bd4a5ee923cdc628`. With Panic latched and USB audio closed, the operator matched the exact 5-1 UID and reassessed the current bus and device address before each ROM operation. Picotool verified 100% of the artifact successfully. Companion versions are running identity replies. Only Alpha underwent ROM verification. The companion recovery paths were preserved without exercising resets. The producer reports 4,512 B to the main RAM limit after static allocations. This is linker space, with no stack watermark measured here.

## Boot and score

The operator issued each deliberate one-shot watchdog ticket from Panic, closed the PC client and left the player alone for 23.5 s through Stop. The PC supplied no MIDI, clock, render data or host commands during the eight bars. **The PC USB cable stayed attached.** No independent cold-power check or physical unplug was performed. Host and worker availability were controlled by the installed firmware. Normal mode 4 and the final ROM reboot both started silent, unlocked and on flash. USB card streaming stayed closed on every restart.

| Mode | Enabled paths | Stereo CRC32 | Worst block | Over 1 ms |
| --- | --- | --- | ---: | ---: |
| 0 | Flash only | 2e57a821 | 1,105 µs | 3 |
| 1 | Flash + Delta | cdca5ba3 | 1,119 µs | 3 |
| 2 | Flash, hub available, Delta off | 2e57a821 | 1,072 µs | 3 |
| 3 | Flash + Delta + USB Halo | 2d32d67c | 1,107 µs | 3 |
| 4 | Normal, no auto-start | zero | 373 µs | 0 |

All 32 bar checksums matched the pinned references. At 48 kHz, the break, return and Stop landed at frames 384000, 576000 and 768000. Delta supplied D5, A5, F5, D5 with four balanced gates. Its answer changed bars three and four including the tail. With Delta already present the four USB Halo attacks changed only bar three. Native Shift + row 2 pad 6 and Shift + Record also produced `2d32d67c`, with 109 flash strikes and four USB strikes.

## Three different control paths

- **Native PC MIDI injection.** On cable 1 use Shift 98, Stop 81, Play 91, Record 93. Pad notes start at 32 on the top row and 0 on the bottom. Kick notes 16, 17, 24 and 25 gave peaks 722, 1449, 2175 and 2877. K8 moved 83 → 86 → 83. Cable 0 sustained D4–F4–A4 through key-up, then released all three. Side note 83 called scene two. Stop and a Shift + Stop cut were verified. Record, navigation, library and fresh key input stayed silent while locked. A new Play unlocked and the next D4 sounded digitally.
- **Bravo over the real black hub.** An R102B bar delivered 24 of 24 events, six hits, zero PC events, no dropped events or stuck keys. Two deliberate reference pictures returned 55 lamp messages each without mismatches. Ordinary live colours differ from these patterns and were not graded against them.
- **Real APC.** The USB tree showed SIM and no physical APC session. Actual key feel, pad gestures, pedal, lamps and local card arming remain unverified. A Bravo session does not prove a real controller.

## USB library and OLED

The normal scan saw 940 entries including 67 SF2, 31 DSPRESET and 442 WAV files. Five prepared files passed the read-only R140 audit. The [card](field-card.pdf) lists the one-based routes exercised via native pad messages. Wait for each folder to open and phase 5 READY before playing. Each selection below used C4 at velocities 46 and 101, for 140 ms and 2.1 s each. A pass required an attack, nonzero digital output, no missing voice frames and a complete release.

| Selection | Preparation / initial bytes | Later bytes per clean note | Clean takes |
| --- | --- | ---: | ---: |
| SoundFont 53, program 0 | 232 ms / 20,700 | 0 | 4/4 |
| Decent Sampler 77, range 48–75 | 825 ms / 20,472 | 1,382,592–1,696,674 | 4/6 |
| Prepared Loop 4 | 98 ms / 5,120 | 0 | 4/4 |
| Prepared Small 5 | 238 ms / 20,478 | 0–62,294 | 4/4 |

MIDI receipt to first nonzero PCM was 0.538–2.086 ms in clean single-note trials, before any card queue. The original SoundFont reported an omitted generator. The stereo Decent Sampler selection reported 24-bit reduction to 16 bits, omitted custom XML and reduced mapping. Both prepared patches reported zero warnings. Full preload, cache reuse and continuing USB reads are distinct. These four patches do not establish whole-library compatibility.

**Streaming limit.** The first 140 ms, velocity 46 Decent Sampler note and its retry after normal reset lost 340,234 and 581,352 voice frames. Playback began and released, but the stereo tail was incomplete. A storage error took the reader offline. Refill failures in the trace count repeated requests, not independent disk failures. Both trials polled the meter during release. Four later trials after re-enumeration with a 19 s quiet interval before reading counters passed, including the same velocity and duration. Trial order, poll load and selected recordings varied. The cause remains open. A separate simulated missing file kept the previous SoundFont playable and retry loaded the requested patch.

Switching under Sustain in both directions held two voices, one from the prior slot, then settled to zero. The prepared Loop triad used RAM and Small played C3–E4–E5 across three regions with 78,850 more bytes read. No missing frames in either chord. For the OLED, scroll was temporarily held still. Three fresh images per selection were reduced to median intensities in the same display area. At an absolute change threshold of 30, SoundFont → Decent Sampler → SoundFont changed 812 / 813 pixels with zero difference on return. Loop → Small → Loop gave 231 / 243 and zero. Firmware identified selections. The camera established visible transitions, without proving legibility. No frames, audio or private names are included.

## Empty-jack USB output and release

One deliberate CDC cue used Bravo’s live session. Alpha paced the 48 kHz stereo score into the R112 USB card at 1/128. The PC client stayed open only for emergency cancellation during the performance. No PC heartbeat, audio stream or clock was supplied. The measured 16,050 transmitted packets included 16,000 music packets, digest `f4ced78e`. Left and right nonzero sample counts were 713,467 and 707,856. Peak before attenuation was 14,113 with no clipping. **26 blocks exceeded 1 ms, worst 1,176 µs.** The queue retained at least 12 blocks. No missed USB frames, DMA faults or underruns were reported. Isochronous OUT has no device acknowledgement. There was no listening or analog check. The installed player offers no USB audio input or native USB audio stream.

A second run cut by injected Shift + Stop ended after 413 music packets. The next key produced zero PCM. After ROM verification and a normal reboot the operator latched Panic on flash and observed 1,557 ms with zero PCM, voices, holds, pedal or refills. Card mode and alt were zero, muted, no receive traffic. SD and GP18–21 output enables read zero throughout checks. No SD or local audio use. All clients closed, SWD deselected, queue and pending zero, all four UART bridges off, output-enable and pull masks zero. The panel remains frozen.

Run `python3 -B r111/verify.py` from the Probe Hub lab to check the sanitized evidence against the pinned Git objects without opening any device. The operator followed the producer card and the R110 operator notes with an independent directed harness. No new firmware build is needed.
