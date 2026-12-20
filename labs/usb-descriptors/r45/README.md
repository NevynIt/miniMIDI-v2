# R45 · A note’s round trip

[Inspect the silent trace](https://ai.dweomyr.it/minimidi/usb-descriptors/#timing) · [Measured counters](results/summary.json) · [Code](measure.cpp)

```text
APC Key 25 mk2    →     YD C     →     Studio Zero     →      YD C
  USB MIDI IN      read + route       Prism · synth A     first stereo PCM
                           ↘
                    LED messages to APC
```

## 20 December 2026 · original powered hub

**All eight physical key presses and releases paired. No gaps in 190,000 live USB audio packets.** Studio confirmed the same 16 MIDI messages, 16 engine events and 190,000 packets as C. Core 0 / core 1 averaged 4.85% / 54.06% over the full live window, including quiet time.

| Input | Pad traffic | Pairs | Median | Range | Audio packets | Gaps |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| APC | Idle | 4/4 | 4.361 ms | 4.360–5.362 ms | 28,559 | 0 |
| APC | Busy | 4/4 | 5.367 ms | 4.358–5.369 ms | 161,441 | 0 |
| Scheduled | Idle | 8/8 | 5.365 ms | 5.363–5.368 ms | 8,500 | 0 |
| Scheduled | Busy | 8/8 | 5.364 ms | 5.362–5.366 ms | 8,500 | 0 |

All eight live attacks took 3 µs from receipt to forward submission and 35 µs to MIDI transfer completion. Both idle and busy had returns in each of two adjacent millisecond intervals. Three of four idle attacks came back in the earlier interval. Three of four busy attacks came back in the later one. Four different taps per condition cannot separate an LED effect from the timing of the synth and USB frames. The controlled replay showed practically identical medians.

The two 8.5 s replay passes used the same scheduled score. Both returned 87,134 nonzero stereo frames and paired 8/8 notes. Three physical keyboard messages arrived during the busy replay. C excluded them and Studio counted exactly 16 MIDI messages and 16 engine events in each pass. The display changed from idle to 17,000 pad messages with no missed USB frames. Studio’s average core 0 / core 1 busy time was 4.90% / 52.78% idle and 4.87% / 52.75% busy. These averages cover each Studio status window. C’s load and peak headroom remain unmeasured.

### What changed during the test

The first startup check rejected a missing MPU stack guard. The final build enables it and verifies its presence after the SRAM launch. Several warm starts discovered only the two hubs. Those attempts failed the identity gate before any notes. Each retry began with the restored original image and a fresh inventory.

The first live implementation discarded all input behind an unset capture flag. C now polls the real bulk endpoint once per frame inside the active take. A native regression sends packets through that same loop and checks automatic mode switching, cleanup and replay isolation. An empty 195 s window ending at 22:45 UTC recorded no keyboard events. It supplies no latency data. Only the corrected player trial and the two scheduled passes on the same C binary are included above.

### Retain the phrase

The original eight key pairs are in the lab checkout under `r45/private/live-2026-12-20T224606Z-L.csv`, outside Git and the web server. The first arrival is time zero. Preserve the relative microseconds, busy marker, USB MIDI CIN, status, pitch, velocity and release. A companion MIDI file uses 100 µs ticks with a marker for each condition. [phrase.py](phrase.py) checks all notes against the CSV on readback using mido 1.3.3 without opening a device.

On the rebuilt rig compare the same packet schedule first, then collect a separate player pass with the same phrase. Measure each from its own clock origin. Do not mix the two populations. Public summaries keep latencies, first frame offsets, exclusions and resource counts only.

### Silent release

[Host and probe record](results/handback.txt) · [Numeric light checks](results/levels.txt)

At 22:46:20 UTC the controller was idle. After the fourth release C repainted the grid for the remainder of the 190 s take, sending 322,884 pad messages. Fresh frames around 22:46:58–59 showed the known pad 0 region at 43.5 / 42.9 versus 33.4 / 32.2 before and 29.7 / 30.1 after clearing at 22:49:33. This supports a visible change and clearing at one corner. Visibility of the far corner was inconclusive. No photographs retained. Player evidence comes from the keyboard endpoint.

Capture ended at 22:49:30 UTC. At 22:49:43 all three original flash images matched, heartbeats advanced, shared pins were released, GP18–20 and PIO were idle and C had all six nodes back. The probe was at slot zero, bridges off, epoch 9903, lock released. The guard saw one additional C UART diagnostic error across that launch and handback (48 → 49), no additional overflow and complete reports. The earlier guard retries and loading attempts also incremented this cumulative counter. USB input, Studio and PCM error counters were independently clean.

## Two starting points, one clock

- **Live** starts at C’s completion of the APC USB bulk IN packet. Both timestamps use C’s microsecond timer. USB polling before receipt, key travel and speaker latency are outside the interval.
- **Replay** starts when C queues the fixed R19 pitches and velocities. D4, A4, C5, D5 twice on channel 1, 120 ms gates at one-second intervals. The first note is due 250 ms into each 8.5 s pass. Keyboard traffic is counted separately and excluded. This isolates the return path from player variability.
- **Stop** at completion of C’s first Studio IN packet containing a nonzero 16-bit sample on either channel. C also records the first frame index within that packet. This measures packet availability, with about 1 ms packet granularity. C keeps counters and discards PCM.
- **Pair** by channel and pitch. Accept Note Off or zero-velocity Note On. Exclude uncertain onsets after fewer than eight quiet packets, during overlap, on a missing packet or with no onset in 40 ms. Retain the exclusions. Count missing USB frames modulo 2048 and failed or malformed IN transactions. Valid packets have 47–49 stereo frames at 48 kHz. Compare C’s counts with Studio MIDI, engine and UAC counters.
- **Busy** repaints four of 40 pad colours every 2 ms, targeting two steady red corners. In live mode this begins after four paired releases with no held key. Output on cable 1 never counts as a player event. Only cable 0 notes are passed through to Studio.

## Firmware boundaries

One temporary RP2040 C firmware runs the player trial and both replays. It reuses [R19](../r19/README.md) descriptor checks and ISO readout, the [R20](../../apc-emulator/hardware/README.md) mk2 packet map and [R29](../r29/guard.py) commissioning. Each USB frame schedules a bounded APC bulk IN token, at most one MIDI forward, then the Studio ISO read and optional pad update. C’s USB controller shares EPX among these transactions. An empty APC poll must yield EPX for the audio read.

On the existing powered two-hub rig the controller occupies 7.4 and the unprobed Studio RP2040-Zero occupies 8.4. C verifies both configs, Studio serial, named ports and clock before opening any stream. The probe is a different Zero on 3-1. Neither the USB audio adapter nor the drive is configured by the test. Only Studio’s **capture** alternate opens. Removing synth A’s echo send temporarily separates onsets. The instrument’s tail with echo enabled would mask later notes. Restore the original send, issue quiet, close capture and clear the lit corners. Check this against Studio status. No local audio, player output, microphone, SD, PC audio path or firmware writes. These are measurements on RP2040 at 125 MHz. They do not predict the RP2350 design with planned 8 MiB PSRAM.

The lab view is static and silent. The reusable part for the unified firmware is the bounded packet observer, pairing and stream schedule in [meter.hpp](meter.hpp), [keys.c](keys.c) and [take.inc](take.inc). The SRAM test is locked to the commissioned YD C. It cannot replace either general Studio UF2. The installed boards retain their own recovery paths. The test has a 3.5 s watchdog, 480 s command limit and 400 s maximum live window. It returns to the installed image when the session ends.

## Repeat the checks

From the lab root with the Pico SDK and Probe Hub's pinned TinyUSB checkout available locally.

```sh
bash r45/build.sh
for test in meter take; do
  g++ -std=c++17 -Wall -Wextra -Werror "r45/${test}_test.cpp" -o "build/r45/$test"
  "build/r45/$test"
done
python3 r45/publish.py
PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python r45/page.py "http://$(hostname -I | awk '{print $1}'):8111"
```

The existing workbench runs with `python3 host/server.py`. The timing tab works without serial access. The browser test blocks media, external requests and device APIs, checks served bytes, changes views and inspects each replay note.

Hardware sessions require a current R45 assignment and the verified original wiring. The session runner checks the primary ledger, STOP, exclusive probe, firmware, live roles and mounted descriptors. Its live mode also takes the UTC end time. The runner restores the original silent handback after every pass. Use `python3 r45/analyze.py A.json B.json L.json --keep PRIVATE_DIRECTORY` on complete session files. It emits timing results on stdout and saves relative CSVs in a private directory. It never writes the keyboard phrase to the public page.
