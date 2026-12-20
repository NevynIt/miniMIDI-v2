# R19 · Studio as an external USB synth

**19 Dec 2026 · RP2040 hardware · Silent bench released 21:09:28 UTC**

```text
YD C  ── MIDI 1.0, cable 0 ──▶ powered hub ──▶ Studio Zero
      ◀── stereo PCM16, 48 kHz ────────────────┘
  └── private RAM       └── APC descriptor reads in take B
```

**Both returns matched the native Studio render exactly.** Each pass lasted 896 USB frames. These are digital timings. There was no listening path.

| Measured on C | A · ordinary hub | B · extra APC traffic |
|---|---:|---:|
| MIDI messages received by Studio | 8/8 | 8/8 |
| Concurrent successful APC reads | 0 | 448 |
| Studio IN packets | 896/896 | 896/896 |
| Stereo frames compared | 43,009 | 43,008 |
| Missing / repeated USB frames | 0 / 0 | 0 / 0 |
| Delay against local PCM | 192 frames · 4 ms | 240 frames · 5 ms |
| MIDI submit to completion of first packet containing sound | 4.374 ms | 5.371 ms |
| Unequal stereo frames after alignment | 0 | 0 |
| Studio USB / DSP core busy | 4.81% / 39.75% | 4.59% / 39.62% |

One run per condition leaves the 1 ms difference unexplained. Stream priming, USB phase and the 64-frame render boundary can affect it. The APC reads ran **after** the IN request on alternate frames. This tests concurrent control traffic across devices. A live player, panel gestures, LED changes, simultaneous playback and sustained saturation remain untested here. [R20](../../apc-emulator/hardware/README.md) records its own LED and received MIDI trials separately.

## What C actually found

[Installed inventory](results/inventory.csv) · [Identity, CDC and handback log](results/run.log) · [Measurements](results/results.json) · [Packet timing](results/timing.csv.gz)

| Location during this run | Identity | Evidence |
|---|---|---|
| PC path 3-1 | Debug Zero `2e8a:000c` · `E6625887D3712437` | Profile `1.0-bench-6584c859e5bb`, slot 3 leads to YD C |
| C root, then hub 7 port 1 | Two Realtek `0bda:5411` controllers | Self-powered descriptors. Existing powered harness, separate C VIN and VOUT. No new supply or current measurement |
| Hub 7 port 2 | Adapter `001f:0b21` | Addressed only by the temporary build. No class configuration or audio requests |
| Hub 7 port 4 | APC Key 25 mk2 `09e8:004e` | 145-byte configuration. Standard 18-byte GET_DESCRIPTOR reads in B |
| **Hub 8 port 4** | **miniMIDI Studio** `cafe:4052` · **`5044466888A8CC1C`** | Address 2. Device and 439 configuration bytes matched. Read product, serial, Prism, Reed and UAC2 GET_CUR = 48,000 Hz |

C's installed [inventory table](../../probe-hub/src/apc.hpp) was read by non-halting SWD after verifying the running image. The temporary host independently enumerated Studio and checked the [same bytes as Studio](../studio/pack.py) before use. USB identification and the CDC responses establish the running capabilities. The downstream flash revision was unavailable.

* UAC2 advertises two channels each way at 16 bits. Only capture interface 1 alternate 1, EP 81 IN, maximum 196 bytes, was activated. Playback EP 02 and feedback EP 82 stayed idle.
* Two bidirectional USB MIDI 1.0 cables share EP 05/85. Only Prism OUT to Studio was exercised. CDC EP 04/84 carried `@status` and `@quiet`. MSC EP 06/86 was advertised and left unopened.
* [The phrase](score.hpp) takes the first four keys and velocities from [R02 Switchback](../../audio-buffers/docs/results/score.csv) at `79af7e0`. D4, A4, C5, D5 start at 64, 256, 448, 640 ms, each with a Note Off 96 ms later. The shortened timing fits C SRAM. Factory Patchbay routes drive Synth A and its echo send.

## Reading the numbers

[The native comparison](local.cpp) uses the same Fixed16 rack, Patchbay and desk with no USB scheduling. Its first nonzero frame was 3,073. C returned frames 3,265 and 3,313 respectively. One initial offset and zero padding predict both channels over every captured frame, including the release tails within the window. No resampling or per-note realignment. One 49-frame packet in A at index 65 accounts for the extra stereo frame. The other 1,791 packets each contained 48. Studio reported zero new underruns, overwrites, late packets, missed blocks, engine faults or dropped MIDI.

[The trace](results/timing.csv.gz) uses zero-based packet order, C timer microseconds and 11-bit USB frame numbers. Times after `bytes` are relative to the sampled SOF. Flag 1 marks a MIDI completion, 2 a validated APC read. MIDI took at most 33 µs to acknowledge. C started IN at +220 µs and finished by +376 µs. APC replies finished by +752 µs. First attack packets were 68 and 69. The wall-clock column ends when C had that packet in memory.

[R02's +2 TDM reference](../../audio-buffers/docs/results/README.md) measured 96 frames to dry and 192 frames to the wet return from A's scheduled wire slot. The USB PCM offsets here are in a similar range. The instruments, score timing and endpoints differ. Neither result measures key-to-speaker latency.

Both RP2040s ran at 125 MHz. Busy percentages use Studio's CDC busy and total time deltas over 971–974 ms including status overhead. The cumulative worst DSP call was 826 µs and worst block 980 µs against 1,333 µs. C's USB loop actively polls. Its completion times are not CPU load estimates.

C used a 44,644-byte SRAM binary and 200,224 bytes of zeroed or reserved data including 193,536 bytes for the take. The link map also reserves an 8 KiB stack and 2 KiB heap. No external RAM, flash programming or SD access. **RP2350 remains a planning target** with 520 KiB internal SRAM. Keep imminent packets and active state internal. The planned 8 MiB PSRAM could hold about 43.7 s of raw stereo or 38.8 s with these 216-byte rows before reservations. No RP2350 timing or PSRAM contention was measured.

## Replay offline

From `labs/usb-descriptors` with the [Studio toolchain](../studio/CONTRACT.md), run

```sh
make test-studio
sh r19/local.sh
python3 r19/check.py
```

The check regenerates the delayed samples, verifies both original PCM hashes and rechecks packet timing and counters. It also detects synthetic silence, a one-frame slip and channel damage. The checked-in data contains no PCM. Private captures were compared in RAM and deleted.

[The C build](CMakeLists.txt) reuses the [USB host ISO helper](../usb-host/iso.c), [Probe Hub enumeration fixes](../../probe-hub/experiments/workbench-usb.cmake) and the [APC lab's probe verifier](../../apc-emulator/hardware/fixture.py). It uses Pico SDK `bddd20f9` and TinyUSB `dae3f9a3` in a private build directory. To compile only, set TUSB to the matching TinyUSB checkout and run

```sh
cmake -S r19 -B build/r19 -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD=pico -DPICO_TINYUSB_PATH="$TUSB"
cmake --build build/r19
arm-none-eabi-size build/r19/hub_program.elf
```

[The dated runner](bench.py) is limited to this claim and binary. The installed images stayed in flash throughout. Studio acknowledged quiet and reported streams and engine off after each take. C cleared the buffer and returned to the installed workbench. A, B and C each matched 49,152 bytes of `01604f693d9d` with advancing heartbeats and idle audio pins. UART errors and overflows stayed unchanged. Both hubs and all three peers returned. SWD was deselected, queue empty, UART bridges off. No speaker, headset, microphone, host playback, card or library use.
