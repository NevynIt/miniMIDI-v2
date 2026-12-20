# R29 · Afterglow without a browser

[Scrub the concert in Labs](https://ai.dweomyr.it/minimidi/usb-descriptors/#concert) · [Measured counters](results/take.json) · [Probe, camera times and handback](results/handback.txt)

**120 seconds of music, 61.85 seconds without a controller, zero late sends.** On 20 December 2026 three RP2040 boards played the same project through an edit, a change of controller and an undo. All **5,760,000 PCM16 samples** and all 180,000 headers matched the local render. The page replays the measured envelope, cues and pad positions silently.

```text
         notes + automation         6-voice PCM
    A ───────────────────────► B ─────────────────► C ──► APC LEDs
    ▲                         edit                 │     undo on C
    └──────────── Velvet + 250 ms echo ────────────┘
    │
    └──► PC · private USB serial recorder
```

| Elapsed | Evidence |
|---|---|
| 0 s | A starts the 48 kHz clock after B and C arm. Both control and recording work without a browser. |
| 8.334 s | A client on B requests the prepared darker Velvet patch at cue 89. All three UART bridges are closed by 8.3506 s. |
| 9 s | C commits at slot 13,500. The effect returns to A three slots later. |
| 70.2001 s | A fresh client opens C. At slot 105,354 it reads cue 735 and the active edit, then requests undo. |
| 71 s | C restores the original at slot 106,500. The client confirms the restored state at cue 768. |
| 120 s | A has received 179,994 identified round trips plus the six initial pipeline blocks. 2,355 attacks and releases, 1,246 cue updates, 55 scene requests, no held voices. |

The two controllers used distinct physical probe UARTs from one Linux process. The host retained the probe lock and a separate read-only recording stream. It supplied no notes, clock, DSP or cue scheduling. The APC received LED feedback only. This trial did not test changing PCs, human gestures, unplugging the hub, or an acoustic path.

## What ran

- **One RAM image.** A verified hardware UID from the probe must match the stable two-pin role. The same image selects the role, USB mode and TDM lane. The loader uses the empty UID job, SRAM comparison and MPU handoff from Stack Boot `bc17b94139ff` R23. The 2.5 s watchdog, bounded run and five-minute image lifetime return to the existing silent workbench.
- **A · Score.** [The R08 packer](../studio/setup/prepare.py) validates the MMS1 CRC, patch hashes, Lua setup and SQP1 contents against [Afterglow](../studio/AFTER.MMS). A loads the 85 editable rows and runs the Sequencer with the 72-entry R04 cue track. Scene requests wait until after callbacks. Harmony uses a minor/major triad on track eight, and pitches fold into the R02 instrument range. The compiled setup omits a resident Lua interpreter and the full Studio mixer.
- **B · Instrument.** [R02's Fixed16 instrument](../../audio-buffers/src/music.hpp) renders up to six voices from the actual received MIDI. The brightness cue controls level in this reduced arrangement. The largest event burst was eight, equal to one MIDI packet.
- **C · Live edit.** The DSP-VM native pole kernels and gain implement Velvet. Host checks compare the 32-frame implementation against the loaded 481-byte Studio effect over 128 blocks of 64 samples. The prepared variant changes tone and gain to CC71 = 5 and CC7 = 86. Both topologies are fixed. As in DSP-VM `1528aefc949d` R18, the incoming effect inherits both pole memories. The 250 ms delay stays on the bus. A second unedited render differed in 0 samples before the edit, 2,969,398 during it and 22 immediately after undo as the carried state settled.
- **Return.** [R02's wire format](../../audio-buffers/src/wire.hpp), lead 2 and a three-slot publish offset give 2 ms per hop. The spare checked positions 23–29 in channel 0 carry cue count, colour/mix, brightness, request or phase/pad, source stamp and pad position. The controller request persists across disconnection. Edits commit on the next whole second, aligned with the 64-frame effect window. A captures C's mono mix with a 32-bit block index, cue count and flags. Eight 72-byte records occupy nine full USB packets. There is no host audio interface on A.

## Timing and capacity

A measured 120.001344 s from PIO start through the final guard slots, from 12:17:15 to 12:19:15 UTC. The last second releases notes and drains the tail. B and C also include their initial wait for A in their elapsed counters.

| RP2040 at 120 MHz | Mean block work on core 0 | Peak work | Worst including backlog | Blocks over 666 µs | Late |
|---|---:|---:|---:|---:|---:|
| A · score and recorder | 25.3% | 802 µs | 804 µs | 54 | 0 |
| B · six voices | 31.0% | 259 µs | 259 µs | 0 | 0 |
| C · effect and cue output | 22.1% | 158 µs | 160 µs | 0 | 0 |

Mean work divides accumulated block processing time by 120 s. USB polling, idle time and other work between blocks are excluded. Core 1 was unused. The lookahead covered A's peaks. Avoid spending the entire average margin on another job. All boards recorded zero invalid blocks, PIO faults and GP18–20 output enables. The recorder had zero short writes, suspensions, disconnects, full buffers or missing records. The peak was 7,538 out of 32,768.

| Profile | Measured or modelled footprint |
|---|---|
| Three physical RP2040s, Cortex-M0+, Thumb, 264 KiB each | Each RAM binary was 130,656 bytes. The highest BSS end was 236,616 bytes from RAM base, leaving 25,528 bytes before the 8 KiB guarded stack reservation. No PSRAM. No flash or SD writes. |
| RP2350 internal RAM, link only | [Capacity model](model.cpp) links all three logical roles together, without USB or pin assignments. Arm Cortex-M33, Armv8-M Mainline + DSP, Thumb, softfp, SDK default 150 MHz, 520 KiB. BSS ends at byte 250,008. The isolated board was excluded. |
| Planned 8 MiB PSRAM, capacity estimate | At 108,000 bytes/s an empty bank holds at most 116,508 full records, or 77.672 s. Even just the PCM fits only 87.38 s. Use a stream for the 12,960,000-byte take. No external RAM, flash or SD contention was measured. |

## Physical checks and recovery

[Two fresh frames per state](results/levels.txt) confirmed **clear → 0 → 2 → 5 → 7 → 0 → clear**. After a baseline, each pair measured a 20 × 20 pixel region at four fixed centres. The columns give changes in mean (2R + G) / 3 for pads 0, 2, 5 and 7. The intended region increased by at least 52 levels. All four ended within 2.3 levels of baseline. The [timestamps](results/handback.txt) give frame ages at capture. C sent 224 acknowledged LED bytes in 28 positions including final clearing traffic, with zero transfer errors or removals. The camera sampled five lit states.

[Three 12 s rehearsals](results/rehearsals.txt) preceded the concert. The first two stopped recording early because the host closed its recorder with the arming bridge. The second showed lost DTR and one additional cumulative B UART error despite an intact reply. Keeping recording alive across all controller sessions fixed capture. The third matched all 576,000 samples. The final concert started and ended with unchanged cumulative UART errors A/B/C = 2/8/8 and overflows 1/0/0.

**Released 12:19:27 UTC.** All three 49,152-byte silent images matched revision `01604f693d9d`, heartbeat counters advanced, PIO and GP18–20 were idle. C had two mounted hubs, the audio adapter, Studio Zero, USB drive and APC. The probe was deselected at epoch 2319, bridges off and lock released. No physical audio, microphone, volume mount or user media access. No hardware activity is needed for the replay.

## Reproduce offline

From the USB lab directory, run the following. The ARM build expects the same Pico SDK and local TinyUSB 0.21.0 Git object as Probe Hub. Set `TINYUSB_REPO` to an existing checkout if needed.

```sh
bash r29/check.sh              # native reference and digest
bash r29/check.sh --arm        # also link the RP2040 image and RP2350 model
make test
PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python r29/page.py "http://$(hostname -I | awk '{print $1}'):8111"
```

The existing USB workbench serves the **Concert** tab at `#concert`. [The verifier](verify.py) compares a private take to both the edited and uninterrupted original renders. [The page packer](trace.py) includes only peak magnitude, cue count, effect state, parameter and pad per 100 ms. The two hashes in [take.json](results/take.json) cover the interleaved record stream and little-endian PCM separately. Raw PCM and camera files stay out of Git.

[The physical runner](session.py) and [guard](guard.py) document this specific, now completed assignment. They require a matching active ledger claim, the reviewed image digest and the commissioned wiring. Reproduction above never runs either one. Use the existing Studio UF2 downloads for stock boards. The RAM image requires the commissioned harness.
