# R122 · Two Picos on one computer

[Line up the beat](https://ai.dweomyr.it/minimidi/usb-descriptors/?take=811#hub) · [Native counters](results/native.txt) · [Two-computer recipe](TWO-HOSTS.md) · [Rehearsal and browser checks](results/check.txt)

**22 December 2026 · Wired R9.** Alpha and Charlie traded 240 MIDI messages and 608 signed stereo markers in a 40-second duet. Every marker arrived at a constant offset in its direction. All compared samples matched. Across 16 takes, 13 passed every check, two exceeded the DMA counter spread target and one failed the MIDI comparison after a disconnect.

```text
Linux client A ⇄ native USB ⇄ Alpha   GP4 →   Charlie ⇄ native USB ⇄ Linux client C
                                    ← GP5
                           Alpha clocks GP8 / GP9
```

Each process opened its own USB RawMIDI, direct ALSA PCM and CDC control endpoint. The launcher waited for Charlie before starting Alpha. No host process forwarded audio or notes. The captures came back over USB Audio. TDM evidence came from each receiver’s counters. No UART notes, physical keys, microphone, monitoring or acoustic output were involved.

## Take 810 · 40 seconds in both directions

Times in ms from write to read at the client API, including driver queues. Both clients used the same monotonic clock. Each direction had 120 MIDI messages and 304 marker timings. The PCM test used stereo 48 kHz S16_LE with a 96-frame period and 768-frame buffer on both sides.

| Direction | MIDI median / p99 / max | PCM median / p99 / max | Client frames written / read | Marker offset |
|---|---|---|---|---|
| A → C | 4.402 / 5.261 / 5.277 | 38.002 / 38.688 / 38.780 | 1,921,128 / 1,919,808 | 480 frames |
| C → A | 4.003 / 5.023 / 5.071 | 38.267 / 38.718 / 38.777 | 1,921,080 / 1,919,856 | 576 frames |

The write queue includes preload and a silent tail. USB starts and finishes on packet boundaries. Compare the signed codes and every aligned frame, including the silent intervals. The file offset alone omits client buffering. Each timestamp covers up to 48 frames. No repeated or missing markers, FIFO restarts, digital leakage, echo or dropped notes appeared in this take.

| Board | USB OUT / IN frames | Playback / capture FIFO range of 384 | Feedback frames per USB ms | OUT 47 / 49 packets |
|---|---|---|---|---|
| Alpha · RP2350B | 1,919,976 / 1,919,904 | 144–264 / 97–192 | 47.9881–48.0864 | 9 / 33 |
| Charlie · RP2040 | 1,919,832 / 1,919,760 | 144–217 / 144–192 | 47.9976–48.0864 | 9 / 33 |

Both received 40,000/40,000 blocks. The first-to-last intervals were 39,999,000 and 39,999,582 µs, a 14.6 ppm difference between board timer readings including service jitter. Both USB links shared one PC. The two-host clock test remains open.

## Why the beat moves

The score scheduled simultaneous left clicks and right MIDI rims. The PCM queue accepted each click about 23–24 ms before the corresponding MIDI write. The receiving board generated a 12-sample rim at the received frame offset with zero silent attack samples. Each comparison used a single stereo capture clock.

| Take | A → C median rim lead | C → A median rim lead | Median PCM submission lead A / C |
|---|---|---|---|
| 811 | 256 frames · 5.33 ms | 223 frames · 4.65 ms | 23.162 / 23.660 ms |
| 816 | 258 frames · 5.38 ms | 200 frames · 4.17 ms | 23.174 / 23.420 ms |
| R143 memory rehearsal | 144 frames · 3 ms | 144 frames · 3 ms | 16 / 16 ms |

For a performance mixer, measure a direction’s lead after opening the streams and compensate locally. A single fixed delay would leave a different residual on each route. The page uses generated pulses and all 192 measured gaps. No private captures are served.

## Exceptions and recovery

* **MIDI.** 801 exchanged D4 velocities 51 and 101 with distinct releases. In 802 and 813 Charlie closed at 2.25 s holding D4 and sustain. Alpha received pedal up, all notes off and all sound off about 366 ms after pedal down, then issued 18 more messages.
* **Reconnect.** 803 failed. Charlie received those three safety messages before the first strike on reopening. The checker retained the failure. Before 804–816 we added a [50 ms input check](drain.py) per verified role. It accepts only silence or the remaining safety sequence and closes before either client arms. A first preflight attempt used the wrong ALSA mode and aborted before arm. The corrected input-only call used SND_RAWMIDI_NONBLOCK. The repeat 813→814 passed. No bytes were pending during the added checks, so the cause and prevention of recurrence remain open.
* **Routing.** 804 and 814 proved exact silence in the unused direction. 805 straight, 806 swap, 808 right, 809 half-sum and 815 left passed, including every forbidden channel. Both 807 and 812 also matched every left-only sample but Charlie’s peak sequential DMA counter spread reached 22 words against a target of eight. Repeat 815 reached one. Those reads include polling time and cannot measure electrical skew. Instrument the time between reads before changing the R109 receiver phase.
* **Timing.** Across all takes, each board accepted 160,000 blocks with zero late publications, PIO faults or missed ages. Peak service / age / masked copy were 201 / 207 / 9 µs on Alpha and 397 / 429 / 13 µs on Charlie. Peak foreground USB passes were 424 and 601 µs. These maxima describe separate intervals. They do not measure average CPU consumption.

## Reproduction and release

Use the [R143 operator guide](../r127/R122.md) and its unchanged private kit from `labs/usb-descriptors` commit `a54d1fa82f12`. Rebuild with `bash r143/check.sh`. R109’s Alpha GP5 timing and the 120 MHz SRAM configuration were retained. For a newly assigned session, verify the current paths and UIDs before using the guide. From the lab directory, the additional preflight is `python3 -B r122/drain.py build/r143/R122 C "${CHARLIE:?}"`, then repeat for A with its own path. Honor STOP and SILENT throughout and interrupt both clients on withdrawal.

Run `bash r122/check.sh http://172.28.0.2:8111` for offline verification on the lab host. This compares the private logs when present, exercises the separate-host checker on deterministic replays and checks the live page with audio blocked. Only counters and relative times leave the private workspace.

**Released 07:09:54 UTC.** Verified R143 and travel manifests. Matched each target by path, full UID and chip in native ROM. Restored Alpha R110 rev 6 and Charlie R95net from the supplied R9 travel archive with directed load verification and an independent ROM verify. Alpha rebooted at 144 MHz with FLASH verified, Panic latched, USB audio muted at alternate zero, no RX/TX, local audio and SD outputs released, and 12,573 ms of zero PCM, notes, holds and tails. Charlie answered its USB ping. Bravo stopped and cleared. No Delta application or probe changes. Clients closed, SWD deselected, queue and pending zero, four bridges disabled and probe output enables and pulls clear. A and C retain USB serial BOOTSEL and probe recovery. Delta retains the P3 resident updater.
