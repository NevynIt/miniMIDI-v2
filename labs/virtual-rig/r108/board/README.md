# A silent eight-bar check for Pico and Pico 2

Use the same isolated R101 digital owner on either bare board. No SD, USB device stack, hub, PSRAM, ADC, DAC or speaker driver is needed. This is a source fixture for the integrator. It contains no bootloader or firmware image.

* `rehearsal.hpp` is byte-for-byte Sequencer `7fedc261542f8c77892100a190e8be594f8a26d3`, `labs/sequencer/r106/rehearsal.hpp`. Its 48 ordered gestures occupy 384 bytes. The index breaks frame ties. Keys and sustain use cable 0, panel controls use 1.
* `check.hpp` links the existing `r101/player.hpp` and checks every bar of limited mono against R106. `example.cpp` demonstrates the isolated digital owner and the required ingress callbacks. Compile as C++20 with `APC_LIVE_SAMPLES=1` and `PATCHBAY_FIXED16=1`. Use the fixed embedded kit and `embedded.hpp` built by `bash r101/build.sh prepare` in APC `3e51dc1857a76ee8c4a7ca0192a71ab9c0dfe433`. Link that commit’s Patchbay engine and Sequencer editor, player, transport and record sources.
* Start with a fresh stopped factory set in RAM. Call `step` from one owner until the result changes from `more`. Never feed an active song, a device queue or an amplifier. For the flash run call `player.init()`. For a separate synth-only run initialize a new player with `player.init(mmb1::embedded,0)`. Call `finish` even on failure. This fixture is for offline checks and has no real-time deadline.
* Expect `complete` after 16,500 blocks, including the 24,000-frame zero tail. At `mismatch` read `frame / 96000 + 1`, `~crc` and `peak` before discarding the test. All integers use 48 kHz frames. The post-master R97 fold divides by two toward zero with a symmetric ceiling of 32,767. Feed each resulting signed sample low byte first to CRC-32/ISO-HDLC, reset per bar. Never include the tail in a bar.

| Reference | Bank CRC | Bars 1–8 mono CRC | Peak |
| --- | --- | --- | --- |
| Flash | 3cc6d644 | 42bae1a3 | 14,257 |
| Synth | 00000000 | cf8c37b8 | 13,510 |

Check deliveries at frames 384000 (bass and kit drop out), 576000 (kit 60, kit 62, bass 38, Reed 62, Pad 50), 672000 (live and recorded A4), 719040 (four live keys still held) and 756000 (pedal up). Stop is frame 768000.

The downloadable kit includes the original `r106/score.csv` in wire order and `r106/deliveries.csv` in mixer order. For the separate emergency test, replace score rows starting at index 41 with `r106/panic.csv`. Check `results/lamps.csv` for the 55 initial packets and 22 changes on the normal flash take. Lamp timestamps identify the start of the observed 48-frame block. `results/bars.csv` excludes the silence tail. `results/runs.csv` includes it.

From `labs/virtual-rig` run `bash r108/build.sh && bash r108/board.sh`. The example runs on the host. Cortex-M0+ and M33 checks compile the translation unit only. Memory after linking, target timing and USB behavior require separate board tests.
