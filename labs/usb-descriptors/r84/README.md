# R84 · Keep playing when Studio goes away

[Inspect the three disconnects](https://ai.dweomyr.it/minimidi/usb-descriptors/#sessions) · [Results](results/summary.json) · [Commands and replies](results/events.jsonl) · [Bench handback](results/handback.txt)

**All 166,416 stereo frames matched the native render.** A played 3.467 seconds of Glass Tide through three USB control disconnects. The capture ran throughout. The PC stayed plugged in and powered A. Everything was silent in the room.

| Control session closed | Away | Stereo frames | First read after reconnect |
|---|---:|---:|---|
| Close and reopen | 467 ms | 22,416 | First note · rev 3 |
| Lose the reply to On Play | 749 ms | 35,952 | On Play · rev 4 |
| Replay On Play from the panel | 517 ms | 24,816 | On Play · rev 6 |

The important rule for Studio is **read before retrying**. A command cut in half did nothing. A complete command whose reply was lost changed the setting once. A busy recorder rejected the edit and kept its previous revision.

## What ran where

- **Board A** ran one temporary RP2040 image. Core 0 owned CDC, UAC2 and the fixed-point 16-bit, three-voice Soft Keys player. Core 1 ran the R43 Lua shells with one R47 sequencer and settings owner. Both use the same rendered-frame counter. DTR closes only the USB console. Queue generations discard stale input and replies. The transport survives.
- **Real PC USB** on `5-1` exposed A's serial number `5044187888936B1C`, VID/PID `cafe:4084`, CDC and one stereo capture stream. A was already alive on the reduced harness before programming. Its UART identity, flash image and advancing heartbeat verified power and identity. The silent idle image leaves native USB absent. No voltage measurement was made.
- **Host assistance** came from Chromium driving the live Reconnect page. Python supplied the serial transport in place of Chromium's port picker, using the actual CDC device. ALSA captured only A's USB IN to a private file. The host rendered a separate reference. The UI shows measured peak bins and needs no hardware to inspect the trace.
- **Replay** supplied APC actions as scripted Lua commands through the probe's physical UART0 bridge. No live APC gestures, hub, OLED, microphones, speakers, audio OUT, SD or MSC. `mm.seq.storage()` reports the test's RAM-only policy, clean/dirty against R47's fixed saved Play value, zero writes and closed media. It does not inspect a user's saved performance.

The source combines [R08](../r08/README.md) Glass Tide track 0, R43 Lua `0bf8326e4251`, R47 sequencer `3027d79abf03` and R82 Soft Keys `7ce0ac1a04ee`. [The build](build.sh) stages these sources locally. The track is a precomputed score of 80 note messages. The board renders every sample, with distinct L/R gains. This focused build omits the rest of the Studio composite and the full-band workload measured in R83. Stock Studio UF2s are unchanged.

## R63 repeat sequence

Use [trial.py](trial.py) for exact commands, [events.jsonl](results/events.jsonl) for order and [analyze.py](analyze.py) for comparisons. Event timestamps are host microseconds since the run began. The three windows come from board DTR markers in 48 kHz stereo frames.

1. Open CDC and read `mm.seq.recordStart()` → `read play 0`. Drop a partial line before newline. Confirm Play 0 over UART. Apply `firstNote` on UART while disconnected, then read First note 1 in Studio.
2. Apply On Play 2 in Studio. Check the same value over UART, arm track 3 and Play. Wait at least 11,520 frames before the first note. During the take, `mm.seq.recordStart('firstNote')` returns `busy play 2`. Stop and retry → `applied firstNote 3`. Re-arm. Velocity zero leaves it armed, a positive note starts recording. Stop. This covers the eight R47 rows before Save. The live busy poll landed at frame 16,944. Timing follows the real clients, so the state comparison allows a longer rest.
3. Start private stereo capture at 48 kHz, S16_LE. Read baseline, Play, close CDC and reopen. Read First note 3 with transport still running.
4. Send `local a,b,c=mm.seq.recordStart('play'); mm.sleep(600); print(a,b,c)`. Close CDC before the delayed print (73.42 ms here). Check On Play 4 from UART and read it again immediately after reopening CDC. Send no retry.
5. Apply First note 5, close CDC, apply On Play 6 from UART, reconnect and verify. Stop, close capture and verify Play 6, clean, no writes. Check the entire stopped-to-stopped capture, including leading and trailing silence. Transport starts and stops exactly once inside this capture.
6. On the integrated release repeat with its own image, settings owner and real controller when available. Budget for the whole band. This result covers control loss only. Cable removal, power loss, saving, the RP2350 and a full release remain separate checks.

## Timing and recovery

The first boot failed during USB discovery. TinyUSB `86ad6e56c170` retained an outstanding ISO IN packet when the host reselected the audio interface. SWD showed the driver panic at `rp2040_usb.c:108` on EP 83. The [existing Studio workaround](../firmware/device.cpp) now disarms only EP 83 IN on interface close in [this image](device.cpp). The original image was verified back after every attempt.

The [first complete take](results/before-sram.json) matched 167,088 frames but one packet took **2,127 µs**. Moving USB service and the render loop into SRAM and making the pitch table static brought the peak down to **141 µs**.

| Final take | Measurement |
|---|---:|
| Render, checksum and queue per 1 ms | 74.13 µs mean · 141 µs peak |
| Device time across 3,467 active packets | 3,466,995 µs |
| Longest active callback interval | 1,035 µs |
| USB frame number discontinuities, late renders, short writes | 0 / 0 / 0 |
| Captured / leading silence / trailing silence | 204,480 / 21,984 / 16,080 frames |
| Stereo frame mismatches / host overruns | 0 / 0 |

The measured work used **7.41% on average** of one core's packet interval. This excludes the rest of USB service and the Lua core. The 3,645 µs startup gap in the cumulative counters predates playback. Active timing follows the USB frame number modulo 2,048 through the first silent boundary. ALSA was terminated deliberately after trailing silence. The SHA-256 covers the entire playing region. The board's running checksum also matched.

## Reproduce offline

From `labs/usb-descriptors` with the listed Git objects, GCC, Ninja, Pico SDK `bddd20f928ce` and Arm GCC available, run the following. The live page uses the existing `python3 host/server.py` service on port 8111.

```sh
bash r84/build.sh
python3 r84/check.py
PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python -B r84/page.py
```

A fresh rebuild matched the tested UF2 byte for byte. The application is 400,684 bytes. UF2 SHA-256 is `cb59c0908a6e9d51d4eedb7e565a16650ba20ac2d425abc09ee659b6a11f27f9`. The offline check recomputes the reference hashes and verifies the recorded transcript. The page test replays those replies. Raw digital captures stay private. For a new authorized capture, `python3 r84/analyze.py build/r84/run-<UTC>` compares actual PCM with the native output.

[yd.py](yd.py) is scoped to the completed claim, the probed A UID and this image. It checks the current assignment and STOP, locks the probe, verifies the original bytes and pins, and restores the entire sector-aligned span in a finally block. The test image has a four-second watchdog. No unprobed board was involved. On 21 December 2026 at 00:41:05 UTC all 401,408 bytes had been restored and verified, with the original heartbeat moving, outputs idle, bridges off, SWD deselected and lock released.
