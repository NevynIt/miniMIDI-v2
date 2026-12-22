# Crossing v1 · R166 build record · 22 December 2026

## Common baseline

First coordinated set, with no previously verified nine-build release. [Requirements](inputs/common/baseline/one-minimidi.md) at `8cd0528288160efd208dc3224f836f8e8f74dd8f` include follow on the applied playhead. [Common manifest](inputs/common/baseline/COMMON.md) pins R164 `1b2d4337a27f7948a8b3abcedb1964254c9f8c37` and R156–R161. All three builds use R163 `4a34d03c4681ffd6beb1c532f270dfb20aa9807b` and the same R166 source `labs/stack-boot@755fecba7b7432e31128d8eefda3cf80d21ad8d6`, directory `labs/stack-boot/r166`. [Packaging revision](REVISION).

[Crossing.mmp](inputs/common/reference/Crossing.mmp) is generation 2 MMP1 with M164 v1. No migration. [Actions](inputs/common/reference/actions.inc), [expected deliveries](inputs/common/results/events.csv) and [fixture hashes](inputs/common/results/baseline.sha256) are unchanged. Compare 59 ordered 12-byte events and 400,000 frames of 48 kHz stereo interleaved little-endian PCM16 exactly, zero tolerance at the deterministic fixed-point boundary. The generation 3 project must also match byte for byte.

## Target results

**The six columns report the full native x86-64 simulation with reference media.** The actual linked ARM images have separate partial emulation results below. Physical results are **Untested** throughout. The one-second recording in check 4 is **Blocked** with only the shipped writable RAM. Check 6 uses a build-time boot selection on the boards.

| Target | Artifact, checksum and recipe | Environment and evidence | 1 Start | 2 Play | 3 Follow | 4 Render | 5 Recover | 6 Exchange |
|---|---|---|---|---|---|---|---|---|
| WeAct RP2350B | [UF2](artifacts/WeAct-RP2350B/WeAct-RP2350B-Crossing-v1.uf2) · [SHA256](artifacts/WeAct-RP2350B/SHA256SUMS) · [recipe](README.md#reproduce-offline) | [Native + M33](results/r9_weact.txt) | Pass | Pass | Pass | Pass | Pass | Pass |
| RP2040-Zero | [UF2](artifacts/RP2040-Zero/RP2040-Zero-Crossing-v1.uf2) · [SHA256](artifacts/RP2040-Zero/SHA256SUMS) · [recipe](README.md#reproduce-offline) | [Native + M0](results/waveshare_rp2040_zero.txt) | Pass | Pass | Pass | Pass | Pass | Pass |
| YD-RP2040 | [UF2](artifacts/YD-RP2040/YD-RP2040-Crossing-v1.uf2) · [SHA256](artifacts/YD-RP2040/SHA256SUMS) · [recipe](README.md#reproduce-offline) | [Native + M0](results/yd163.txt) | Pass | Pass | Pass | Pass | Pass | Pass |

### What ran

- [verify.sh](verify.sh) audits every UF2 block, family, address, payload, board label, embedded project, linked driver symbols and SRAM extent. It decodes each actual 424-byte USB configuration with two duplex MIDI cables, two audio directions and MSC. A fresh export reproduced all three UF2 files and evidence logs.
- [harness.py](harness.py) adapts the reference runner in the build tree. Its assertions and action script drive [the same board adapter](rig.hpp) through simulated R163 USB callbacks. Keyboard, piano and APC use the host side. The second APC uses native USB. Check 3 includes step 4 → 5 and 8 → 9, held edits, jump, wrap, Detail and stopped browsing. Each run sent 301 lamp packets and reached peak 9297. A stale input after address change was refused. Slot, pedal, panic and retry checks passed.
- [targets.cpp](targets.cpp) separately uses the actual RAM quotas. It tests a missing SD socket, failed sector read, refused writes, busy PIO, DIN fallback, USB keys to MIDI channel 6, external audio loss while native output continues, paired APC teardown, BOOTSEL and watchdog dispatch. The longest admitted take on each profile was recorded, overdubbed, exported, reopened stopped and undone. External memory was absent throughout. The separate admission model permits 8 MiB only on WeAct with explicit capacity.
- [emulate.py](emulate.py) maps each SDK binary, initializes RAM and executes C++ constructors and the application entries in Unicorn. The first 2,880 played frames match the reference note exactly. Each image rejects the overlong print, records 1,440 frames, frees the source, repeats two identical laps, overdubs and restores the original on Undo. It bypasses ROM boot, peripheral setup, watchdog and real-time scheduling. No execution speed claim follows.
- Each simulated target exported generation 3 to the pinned R164 WebAssembly player in Node. It compared inputs at five chunk sizes and returned generation 4 with the Hybrid edit. Each target reopened stopped and recovered both takes. A separate SDK build per board embedded that returned project and played 48,000 overdub frames and 48,000 original frames after Undo exactly from flash in ARM emulation. The release images retain the generation 2 project. This tests the WASM boundary. A release-to-release transfer involving another target owner remains with R171.

### Resource measurements

| Board | Raw firmware B | Internal SRAM B | Static B | Core 0 stack B | Remaining gap B | RAM takes including IDs B |
|---|---:|---:|---:|---:|---:|---:|
| WeAct B | 324288 | 532480 | 451524 | 32768 | 48188 | 286728 |
| Zero | 343700 | 270336 | 216620 | 32768 | 20948 | 40968 |
| YD | 343684 | 270336 | 216620 | 32768 | 20948 | 40968 |

Single core. Static use includes RAM code, alignment, 86,496 B player, 21,816 B adapter and take banks. Gap is linker space before dynamic use. The emulated short path touched 9,820 stack bytes. This is a lower bound for real operation. Three program pages and six voices are configured, with two prepared readers. Physical CPU deadline margin, USB clock drift, sustained polyphony and worst-case interrupt stack use are unknown. No fitted PSRAM is assumed.

## Differences to carry forward

| Target and check | What the player experiences | Evidence and cause | Workaround | Owner and next verification |
|---|---|---|---|---|
| WeAct 4 | New print with parent limited to 700 ms | Two 70-page RAM banks. A 100-page pair needs 409,600 B | Play existing full takes from flash or print shorter | Stack Boot to qualify fitted memory and sustained page service |
| Zero and YD 4 | New print with parent limited to 100 ms | Two 10-page RAM banks. RP2040 internal memory cannot hold the full pair | Use prepared takes or short loops | Stack Boot and storage owner to verify a writable streaming backend |
| All 1, 2, 5 | CDC controls required for initial consent. Carrier host, SD and DIN are optional. Host audio limited to R112 output. Physical reconnection and recovery untested | Offline scope. Simulated transport and allocation only | Use local instruments and native digital output with matched endpoints | Stack Boot to commission each board, verify identity, disconnect under load and recover to the same UID when authorized |
| All 2, 4, 6 | Prepared samples only. USB and SD sectors read-only. Physical assignments survive reconnect in RAM. Project exchange uses CDC export and explicit boot image rebuild | No live library importer, writable card backend, hot project swap or persistent socket store in these adapters | Save a copy, preserve source media and rebind after restart | Target and storage owners to verify persistent assignments and transactional import on each release |

Offer the three board-specific packages together for offline comparison and later controlled commissioning. Keep the hardware qualification open. See [installation and recovery](README.md#select-one-standalone-target). No physical access, playback, publishing or push occurred.
