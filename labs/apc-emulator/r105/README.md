# R105 · Alpha and Delta

[Play the eight bars locally in a browser](https://ai.dweomyr.it/minimidi/apc-emulator/r101/#r105) · [Installed WeAct UF2](../artifacts/APC-Live-R105-weact_r80.uf2) · [Measurements](results.json)

**Handback on 21 December 2026.** Alpha was stopped in Panic. GP18–21 read `audio_oe=0`, with no gates, sounding voices or open clients. The probe passed idle, all four bridges were off, SWD was deselected and pulls and enables were clear. Delta retained its Halo104 app and P3 resident. Jill took the panel and RP2350 for wiring. No pending flash or SD write.

## Play card for a future assigned operator

1. Check the current wiring handback before powering the panel. This image uses native USB device and I²C1 on GP2/3 only. Leave local monitoring off for the digital check. Select **miniMIDI APC** as a stereo 48 kHz PCM16 input on the computer. Its output to the computer is the post-master mix. Computer playback into the board is discarded. The drive’s START.HTM opens an independent browser synth.
2. On native USB serial, send uppercase lines ending in LF, one at a time. Check `INFO` for `host=0 speaker=0 audio_oe=0 sd=0` and `bank=flash`. If any of those four zeroes changes, stop. A fresh boot waits silently. If still in Panic, release all buttons, send `PLAY` then `STOP` before starting a score.
3. From factory state send `SHOW` or press Shift + Record. Four kick strengths lead into D4–F4–A4 on Reed, held by the pedal. Kit and Bass stop for bars five and six, then return. The player stops after bar eight. For the duet, send `HALO ON` while stopped, then `SHOW`. Listen for D5–A5–F5–D5 on Bell in bar three. Check `HALO` for one accepted reply and four on/off pairs. `HALO OFF` removes the worker part.
4. To play by hand, use `HALO ON` from stopped for 120 BPM. Press Play and hold D4, F4 and A4 across beat three. Try a soft chord, then one at velocity 88 or higher. Delta answers with two or four notes in the next bar. K8 controls master level. Finish with Shift + Stop or `PANIC`. Confirm `STATS` shows `playing=0 panic=1 audio_oe=0` across the status fields and `HALO` shows `gates=0 voices=0`. Record and SHOW cannot clear Panic.

### Native MIDI replay

These are **computer-facing, zero-based** cable numbers. Send note releases too. One tap of decimal note N means Note On at 127 then Note Off at zero. `PORTS` counts all four cables. Cable 0 is the USB patchbay row and 3 is Guest.

| Cable | Action | MIDI |
| --- | --- | --- |
| 1 · Panel | Play, Stop, Kit page | Tap 91, then 81. Tap 98 once and release, then tap 37. |
| 1 | Kick levels | Tap 16, 17, 24 and 25 about 400 ms apart. |
| 1 | Reed and its controls | Tap 98, 38 and 34. Hold 98 and tap 71, then release 98 for the Device knob bank. |
| 2 · Keys | D4 under pedal | Hex `90 3e 5c`, then `b0 40 7f 80 3e 00`. Release with `b0 40 00`. |
| 1 | K8 up and back, tone and send | Hex `b0 37 01 b0 37 7f`, then `b0 30 05 b0 35 04`. |
| 2, then 1 | Interrupt a held chord | Hex `90 3e 64 90 41 63 90 45 65` on 2. On 1 hold 98 and tap 81, then release 98. Release keys. Tap 93 and try SHOW. Only a new Play should restore the band. |

## Physical evidence

| Alpha build | Result |
| --- | --- |
| R101 from `3e51dc1857a7` | Native stereo worked. Worst block was 3,314 µs. At 17.567 s the player had rendered only 620,736 score frames. |
| SRAM at 120 MHz | Worst 1,593 µs. Still missed the 1 ms deadline. |
| SRAM at 150 MHz, active voices and routes, dry candidate `c91337b8f4c8` | Eight bars in 768,000 frames. Stereo CRC32 `2e57a821`, 956 µs worst. Native USB MIDI received 40 panel and 9 key packets. Kick window peaks rose 492 → 987 → 1,481 → 1,960. Sustain held D4 after key-up, then decayed to zero after pedal-up. Master 83 → 86 → 83. A chord peaked at 9,109. The sampled Panic window was zero, fresh Play peaked at 6,574, then Stop gave zero. Seven queue overruns appeared at reader close in the separate MIDI trial. |
| Installed `d36c614cc7a4` with Delta | Timed out stale reader demand after 2.2 ms without USB IN requests. One full digital duet including reader close had zero queue losses, resyncs, rail hits or late blocks. Worst 961 µs of 1,000 µs. Left/right peaks 13,831 and 14,113, with 766,908 differing frames. R97 fold meter 13,972. The 18-second read contained 9,600 leading zero frames and 86,400 trailing zero frames. All eight stereo bar checksums matched the native oracle. |

The installed worker answered after 672 frames (14 ms measured at block boundaries). Alpha sampled the held Reed at frame 144,000. The first Bell note was scheduled at 198,000. The full take had 109 flash strikes and stereo CRC32 `cdca5ba3`. Only bars three and four differ from the dry oracle, including the release tail. Alpha alone rendered the sound. The Bell uses synthesis because flash contains drums and Reed only.

Targeted BOOTSEL, load with verify, separate verify and reboot succeeded on Alpha. On the final image a serial `REBOOT` with clients closed returned to stopped factory state with 2,445 internal blocks before the first status read, no hits and zero peak. With USB open, 1.630 seconds advanced 78,240 score frames. Only the internal 1 ms timer advances music. The watchdog is fed by render progress and selects ROM on timeout. No forced watchdog expiry or independent cold power cycle was tried.

**Limits for R110.** Jill interrupted the final dry repeat for wiring. The final counter reached 768,000 and the reader closed before a second dry checksum was collected. The MIDI hand-play trial was on the preceding dry build. Repeat that traffic on the installed image when assigned. The measured margin is 39 µs on this song. Dense edits, sustained streaming drift and end-to-end live note latency remain unmeasured. Physical APC keys and lamps, Bravo via the hub, local I²S, speaker, mic, SD and SD-only Halo were outside this R95 profile. No acoustic recording or raw capture is included.

## Rebuild and compare offline

Start in `labs/apc-emulator` with the [R101 toolchain and pinned modules](../r101/README.md). These commands perform no device discovery or flashing.

```sh
bash r105/build.sh
python3 r101/check.py safe r105
bash r105/test.sh
node r101/parity.cjs
# With the lab server running on port 8103
node r101/browser.cjs
```

The UF2 SHA-256 is `d36c614cc7a43cdfb33454f2ccfc689615622f42d2247d18ee897e6e2878f2a7`. The binary is 428,800 bytes. Static SRAM through BSS is 362,388 bytes with 161,900 bytes to the heap limit before allocations. The disk stays in flash. The SDK runs the RP2350 at 150 MHz. The R101 build remains byte-identical. The browser continues to run the dry R101 score.

[Answer](answer.hpp) uses [Halo104](r104/halo.hpp) and [Bus](r104/bus.hpp) unchanged from Stack Boot `2108a8d2c362`. Core 0 polls the 100 kHz link to 0x34 with a 25 ms timeout. Core 1 issues one request halfway through an eligible bar at 120 BPM. It checks the response and target before routing into a private Bell source. Stop, scene change, mute and Panic retire that part independently. A restart is detectable on the next exchange. [Native tests](test.cpp) cover absent, bad, restarted, wrong-bar and late replies, scene change, keyboard detach, frame rollover and cancellation. The composer is present only in the worker and test oracle.
