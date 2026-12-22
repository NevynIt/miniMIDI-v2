# R165 · Crossing v1 · 22 December 2026

## Common baseline

First coordinated set. No prior verified nine-target release. [Shared baseline](baseline/COMMON.md) and [requirements](baseline/one-minimidi.md) at `8cd0528288160efd208dc3224f836f8e8f74dd8f`, including four-row follow on the applied head. R164 player `1b2d4337a27f7948a8b3abcedb1964254c9f8c37`. R164 release packaging `d3fd80f76d9735c26dcb1640bd04cdef955f9e65`. The runtime and reference sources match the player pin. R162 panel `06f5df3cfdfa092f1ab5790158b694cf2ecd76b1`. R163 RP I/O `4a34d03c4681ffd6beb1c532f270dfb20aa9807b`. [Preparation](prepare.sh) verifies each package, uses the R164 copy of R158 throughout, keeps the R163 USB helper and changes the example stack allowance only in scratch.

[Crossing.mmp](reference/Crossing.mmp) is MMP1 generation 2 with M164 v1. No migration. Use the same [actions](reference/actions.inc), [expected events](results/events.csv) and [hashes](results/baseline.sha256). Compare all 59 ordered 12-byte deliveries, 400,000 interleaved stereo PCM16 LE frames at 48 kHz and generation 3 project bytes exactly.

## Target results

The first row covers the integrated player on x86-64, simulated transports and the Node WASM exchange. The second row describes the physical target. The separate ARM run below adds processor evidence.

| Target | Artifact, checksum and recipe | Environment and evidence | 1 Start | 2 Play | 3 Follow | 4 Render | 5 Recover | 6 Exchange |
|---|---|---|---|---|---|---|---|---|
| Waveshare RP2040-PiZero | [UF2](Crossing-RP2040-PiZero.uf2) · [SHA-256](SHA256SUMS) · [recipe](README.md#reproduce-offline) | [Native simulation and WASM](evidence.txt) | Pass | Pass | Pass | Pass | Pass | Pass |
| Waveshare RP2040-PiZero, physical | Same application | Offline only | Untested | Untested | Untested | Untested | Untested | Untested |

Firmware source on `labs/mmedia` is `1fbe727c1d4d7fee2e538ee3e907fd93cbf4a6ae`, directory `labs/mmedia/r165`. [REVISION](REVISION) identifies the handoff commit including documentation and the optional emulator. UF2 SHA-256 is `a499200b8e9040d8038c37b76cca8b76ca3fa996a9835c159664333c05a830f0`. The [audit](audit.py) checked RP2040 family, continuity, all 7,253 payloads against the linked image, recovery symbols, scratch bounds and factory content. A fresh export rebuilt byte for byte.

### What ran

- [Native replay](instrument.py) instruments a scratch copy of the R164 test harness. It uses the R165 player, second physical routing graph, 1–48 frame renders, R163 packetizer and R165 tape and save callbacks on simulated flash. It checks full USB packets and any partial tail across restart. The fixture injects the six player roles directly. All six shared checks passed, including the original stale-ticket, missing-Dusk, admission and held-edit assertions. Peak 9,297. No analog measurement.
- [Board integration](check.cpp) separately drives native USB MIDI and audio, APC key/panel feedback and reconnect, timed host output, P85 selection, peer admission and PCM halves, missing and available panel, step follow and edit, expander loss, FAT12 import, corrupt file, failed card, torn preference, boot fallback, recording, save, reopen, BOOTSEL and watchdog dispatch. R163's replay decodes the descriptor extracted from this ELF. R162's mock driver tests cover SPI failure and cleanup. R165's actual `concert` command reproduces the first 304,000 frames through simulated native USB and saves the identical 505,342-byte project. Native C++ tests passed under ASan and UBSan.
- [ARM emulation](emulate.py) runs the linked RP2040 image's constructors, player, concert and save code in Unicorn M0 with 264 KiB SRAM. It models memory and arithmetic helpers, single-core locks, watchdog refresh and aligned flash operations. It observes the existing Host event callback with one quiet tick removed from timestamps. All 59 events, 304,000 frames and the saved project matched. Resetting SRAM, reopening the saved flash bytes stopped, playing the overdub and undoing it matched the last 96,000 frames. This bypasses ROM boot, peripheral setup, elapsed time, IRQ load and the physical CDC/USB loop.
- The x86-64 target harness wrote [After.mmp](reference/After.mmp), generation 3. R164 Node WASM matched five chunk sizes, selected Hybrid and exported [Return.mmp](reference/Return.mmp), generation 4. The native harness reopened that exact return stopped with nine score events, take 2 and its parent. No inter-device transfer was attempted.

### Linked resources and runtime limits

| Resource | Bytes or limit |
|---|---|
| Linked flash | 1,856,744 bytes in 16 MiB, including 131,072-byte snapshot and 1,466,368-byte writable reserve. 14,920,448 bytes beyond the padded UF2 payload. UF2 file size 3,713,536 bytes. |
| Static RAM | 181,804 of 270,336 bytes. Player 86,496, rig 23,568 and LCD 2,108 are included. |
| Stack and margin | Core 0 stack 32,768 bytes. Gap from static end to stack bottom 55,764 bytes before heap use. Largest individual compiler frame 9,736 bytes. Model touched 11,804 on concert/save and 9,796 on reopen. No physical stack watermark. Core 1 unused. |
| Clock and workload | 120 MHz, 48-frame foreground ticks, 1 ms target. Six DSP voices, three program pages, two mono-note sample readers. One second of stereo print plus one overdub, 100 pages of 2 KiB per take. |
| Flash and SD | Two 512 KiB project slots, two 4 KiB preference sectors. Read-only FAT12/16/32 import staged in flash. Recording programs flash synchronously. Timing, wear and power-failure margins require commissioning. |

## Differences to carry forward

| Target and check | What the player experiences | Evidence and cause | Workaround | Owner and next verification |
|---|---|---|---|---|
| PiZero 1–6 | Real boot, timing, hotplug and electrical recovery unknown | Offline run, no board or output devices | Use the digital replay and keep the verified travel build installed | R165 owner on a future assigned bench, first check silent boot, watchdog, late counts and USB PCM during print |
| PiZero 2–3 | HAT and peer cannot coexist. Peer also excludes J2 | [Pin conflicts](WIRING.md) and both PIO banks claimed | Isolated interposer for HAT or headless peer with interposer removed | Hardware owner to verify continuity, clocks, pixels and buttons before commissioning |
| PiZero 2, 4 | Fixed host audio profile, no arbitrary host input, external P85 bank output or general MIDI Thru controls | R163 capability limits and console scope | J1 stereo, local P85 and explicitly selected controller ports | R165 owner to qualify each real endpoint and reconnect |
| PiZero 4, 6 | Prepared PCM16 only, short tape, no raw SF2 or Decent Sampler import, no SD writes | Crossing reader profile, bounded flash store | Prepare the MMP1 upstream and import a copy. Export saves before installation | Storage and mMedia owners to measure worst-case program stalls and test a larger library |

Offer this as an **offline comparison candidate** with the pinned Crossing v1 set for R171. Keep the nine-target release decision with R171. [Install, hookup and recovery](README.md#first-performance) apply only to the standalone board. No physical run, push, live deployment or travel-image change occurred.
