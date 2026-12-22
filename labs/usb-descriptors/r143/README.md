# R143 · The two-desk rehearsal

[Try the click and rim](https://ai.dweomyr.it/minimidi/usb-descriptors/#hub) · [R122 operator commands](../r127/R122.md) · [Paired trace](results/paired.txt) · [Build and browser checks](results/check.txt) · [File pins](results/SHA256SUMS)

**22 December 2026 · Offline pass.** The private R122 kit is in `build/r143/R122.tar.gz`, also unpacked as `build/r143/R122/`. Use the R143 images and matching clients **in that kit**. Physical R122 needs a separate assignment. No board, ALSA device, microphone, speaker or live USB API was used here.

## Start here

From the lab folder on the producing checkout, run the following. Omit the URL for a build without the muted browser test. The complete run rebuilds R127, the two R143 targets and the Linux clients, checks the kit after extraction and compares the results with the committed pins. It preserves any private takes already present.

```sh
bash r143/check.sh http://172.28.0.2:8111
cd build/r143/R122
sha256sum -c SHA256SUMS
python3 -B r127/pair.py 701 straight midi
```

The example is a **MODEL** replay. Expect 24 messages in each direction and 3 ms deterministic delivery. Choose a fresh number on repeat. For hardware use the [R122 recipe](../r127/R122.md) in the verified kit. Begin with Charlie, then Alpha. Take 801 must show **NATIVE**, 24 messages each way, no audio endpoint traffic and 8,000 good blocks per receiver.

## What ran together

```text
client C ⇄ memory USB ⇄ TinyUSB C ⇄ 1,536-byte R120 blocks ⇄ TinyUSB A ⇄ memory USB ⇄ client A
```

Each **PAIRED** process runs the [same take loop](../r127/perform.hpp) as its native client and the [firmware foreground](../r127/firmware.hpp) with a memory USB controller. The desktop substitutes queue operations for ALSA, CDC requests for a tty and one socket pair for the two TDM data lines. Each direction carries only a sealed R120 block per virtual millisecond. The desktop does not execute ARM instructions. The physical clients have no socket path. They share only launch status and compare files after both exit.

| Virtual test | Result |
|---|---|
| 801–802 · MIDI only | Both played D4, velocities 51 and 101. Charlie closed at 2.25 s with the pedal down. Alpha received pedal up, all notes off and all sound off 4.2 ms later. Alpha still sent its entire 24-message part. |
| 803–809 · Stereo PCM16 | Each isolated return was exactly silent. Straight, swap, left, right and signed half-sum passed every sample check including the silent tail. |
| 810, 812, 813 · 40 s each | Matched rates, then opposite USB frame rates of +300 and −300 ppm in both orientations. Per direction and take, 120 MIDI messages and 304 signed markers. No slip, leakage, repeat or FIFO fault. Peak fill over the skewed takes was 264/384 frames for playback and 296/384 for capture. |
| 811 · Same beat two ways | All 48 rims each way began 144 frames before the left click. The Lab page replays four pairs from Charlie’s simulated return and offers a local delay control. At 144 frames the attacks align. |
| 814–816 · Faults | Ignoring feedback gave two playback FIFO faults on Alpha and three on Charlie. Both rejected a damaged block at 1,900. A synthetic GP8 output enable prevented arm. |

Nominal client API median/p99/max were **4.2/4.2/4.2 ms MIDI** and **29/29/29 ms PCM**. At +300 ppm on A, PCM was 30/31/31 ms A→C and 28/29/29 ms C→A. The signs reversed with the rates. The virtual host checks every 200 µs and preloads 768 frames (16 ms) ahead of the scheduled MIDI. The trace offset was 528 frames (11 ms) between PCM arrays. Sample positions, API delivery and the 144-frame transport hop describe different boundaries. The test rim starts immediately at its received offset. Real kernel buffering, oscillator differences and acoustic delay remain unmeasured.

The paired test exposed a final heartbeat racing DONE and leaving an idle error before stats. Both clients now finish renewals at least 150 ms before the expected end, inside the 750 ms lease. The checker also rejects a missing active source, malformed board counters, wrong desk and late cleanup. The independent R127 model reran all 25 two-minute cases across 287,975,040 frames. Its drift parameter changes USB **period**. R143 changes USB **rate**.

## Physical handoff

| Target | Image in kit | Flash bytes | SRAM span / heap gap, bytes | PIO1 words |
|---|---|---:|---:|---:|
| Alpha · WeAct RP2350B, P2 | `build/r127/A/R143-A.uf2` | 55,996 | 107,256 / 417,032 | 14 |
| Charlie · YD RP2040, P4 | `build/r127/C/R143-C.uf2` | 62,060 | 116,172 / 145,972 | 11 |

Each reserves 4,096 stack bytes, PIO1 SM0–3 and DMA0–3. The span includes the SRAM program and static storage. The gap is link-time headroom. No PSRAM is needed. Both flash images boot into SRAM, retain a four-second watchdog, CDC reboot and BOOTSEL, and check full board identity. The clients check the R143 role and idle GP2–22 output enables before arm and on final readback. A cut desk is checked on reconnect. Check GP4 and GP5 ownership and Alpha’s sole GP8/9 clock before testing. Keep B stopped, Delta and the probe unchanged, and GP18–21 released.

Audio Buffers R109 release `189060f507c8` qualified GP5 on this harness. The pair uses its recommended Alpha-only rising + 4 ticks at 120 MHz. R109 ran a different payload. **R122 still needs actual USB enumeration, cold starts, skew, deadlines, CPU timing, duplex streams and client loss on the wired panel.** Keep the verified R111 travel archive available. Rediscover native paths by full UID, follow the current primary BENCH guide and check the latest release before any change. Use only one computer with two independent native clients for R122. The two-computer recipe is for later.

### Rebuild inputs

* R127 base `2fc9bb29481d4c89185356f9bc04542cdf105f30`, R120 signed fixture `a651c54991da2cf1c18c10dcb07f8627369f1658`. Only the board transport header `pico.hpp` comes from R109 `1b4f3c53da26c36c6660c1f2c0f8d77346ac1d10`.
* R95 board map `70a0412859762f747ed94b5c57eeb0b1a0072282`, Pico SDK `bddd20f928ce76142793bef434d4f75f4af6e433`, TinyUSB `dae3f9a366bfcddbf9dcf1b48d7500286a849539` with R127’s first-feedback seed. Use the existing offline Git objects and tool cache on the lab host.
* ARM GCC 12.2.1, x86-64 Linux GCC 12.2.0 and libasound. The [archive and clip hashes](results/files.sha256) pin this build. Keep the hardware-specific kit, IDs and any takes private.
