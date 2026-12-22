# R131 · Wired R9 after the panel returned

**Released silent at 23:07:47 UTC on 21 December 2026.** Alpha’s installed R105 player is verified and in Panic. Delta runs Halo104. The probe and target flash images stayed in place. All temporary Alpha programs ran in SRAM.

[Measured replies](observations.txt) · [Machine-readable handoff](handoff.json) · [Earlier R95 checks](../r95/README.md) · [Saved lab report](https://ai.dweomyr.it/minimidi/probe-hub/#r131)

| Path | Decision for the next assigned operator |
|---|---|
| Black USB hub | **Enumeration passed.** The hub, Bravo and the sound card answered on six consecutive attempts after one miss. Allow a bounded discovery period. Use actual device and interface descriptors. |
| Local audio | **Blocked.** Keep GP18–21 inputs through boot, Panic, normal use and recovery. Omit the local I²S backend and GP20 output override. Leave previously warm Mic 1 completely isolated. |
| microSD | **Blocked.** Keep SPI1 off from boot. Use the embedded bank. The test stopped before sector or filesystem access. |
| APC | No APC descriptor appeared. Its physical presence is unknown. The native USB name “miniMIDI APC” belongs to Alpha’s player. |

## What changed on USB

Before enabling the host, four runs of 2,000 raw pad observations 200 µs apart gave GP19 through GP16 = `1001` throughout, with output enables clear. R95 saw `1000`. D+ now sits high. GP19 still sits high. Pico-PIO-USB later inverts the inputs. Its software state mask `c` alone cannot distinguish the missed attempt from the successful ones.

Alpha used GP16 D+, GP17 D−, 120 MHz, SM0–2, DMA7 and the R95 VIA hub descriptor request fix. Each trial started from a fresh RAM boot with the panel powered throughout. After each window a watchdog reboot returned Alpha to the installed player. There were no power cycles, plug changes or audio transfers.

| Host | Windows with all three device descriptors | Detail |
|---|---:|---|
| PIO0 as in R96 | 4 / 4 | Two initial traces, then two with downstream configuration and identity rereads |
| PIO1 as in R95 | 2 / 3 | First R95g run empty, then the trace and the same R95g image both succeeded |

Alpha submitted the first setup request 216–217 ms after host start in the five instrumented runs. In each initial trace the host controller completed 163 transfers successfully. All three extended traces counted 178 each, zero reported failures and zero removals. Each ran for about eight seconds. They independently reread both configurations at four seconds and matched all 16 characters of Bravo’s USB serial against P1. The input-only PIO2 sampler recorded line-state counts during the first setup. It cannot establish signal integrity, rail voltage or current margin. The first miss remains unexplained.

| Device | Configuration observed |
|---|---|
| Root `2109:2822` | Class 09, one hub interface. The two mount callbacks represent its downstream devices. |
| Port 2 `001f:0b21` | Audio control 0. Audio streaming 1 and 2 each have idle alt 0. Alt 1 advertises 48 kHz, 16-bit stereo OUT `03` and mono IN `83`. Maximum packet sizes 384 and 208 bytes. HID 3 has interrupt IN `82`. |
| Port 3 `2e8a:000a` | Bravo R95net. CDC control 0 with interrupt IN `81`, data 1 with 64-byte bulk `02` and `82`, vendor 2 with no endpoints. |

**Integration use.** Reserve PIO0 SM0–2 and DMA7 for the R96 host. Avoid the old strip routine that claims SM0. PIO2 SM0 and DMA6 belong only to the diagnostic. A bounded two-cable Bravo replay through this hub would test MIDI transport next. No CDC payload, USB audio stream, HID report, MIDI packet or lamp traffic was exercised here. The direct 5 V feed is operator-reported. Electrical headroom and cold-start behavior remain unknown.

## Clock and reader checks

**Clocks first.** Jill returned the panel with Mic 1 disconnected. With inputs released and a pull-down, GP19 stayed high even after the input buffer was disabled for 25 ms and re-enabled. GP18 stayed low even during a separate 20 ms weak pull-up. Both results repeat R95. No GP18–21 drive occurred, including at diagnostic boot. We skipped the zero stream, speaker phrase and Mic 2 capture. The readings cannot identify a short or its location.

**Card labels.** The saved [panel reading](../wiring/model.json) lists reader labels 3V3, CS, MOSI, CLK, MISO, GND. The expected connections in that order are Alpha 3V3, GP13, GP11, GP10, GP12 and GND. The recorded Alpha ends are grey CS, purple MOSI, green CLK and blue MISO. Jill reported exchanging green and blue at the reader and explicitly approved this fixed-map test without a new physical trace. Actual reader-end continuity remains unconfirmed. GP12 stayed an input. We never tried an alternate pin assignment.

| Read-only test | Result at Alpha |
|---|---|
| Slow GPIO CMD0 at 2 mA drive | 280 clocks, no output readback mismatch, response `ff` |
| SPI1 at 125 kHz | No CMD0 idle reply, `ff` |
| SPI1 at 300 kHz with independent 12 MHz PIO sampling | 96 initial, 176 selected and 8 trailing clocks. All 176 MOSI bits matched the reset command and padding. MISO stayed high on all 8,359 selected samples. Response `ff`. |

A valid reset response would be `01`. No sector reads, writes or mount. To distinguish harness faults from endpoint faults, the next physical check is powered-down continuity from GP19 to LRC/WS and GP18 to BCLK/SCK, including isolation from supply and ground, then all six reader labels and card seating. Keep Mic 1 out. The transmit check covers only the pads at Alpha.

## Installed state and recovery

Rediscover by full UID every time. The cached probe and Charlie paths in the older guide were exchanged on reconnection. These observations apply only to this handoff. Use the [bench procedure](../../environment/BENCH.md) under a fresh assignment.

| Unit | UID | Check and update path |
|---|---|---|
| Probe on `7-1` | `50444668805F701C` | Four ports, protocol 2, `1.1-four-3329c2b7dee9`. Self-test and idle passed at both ends. Preserve the probe. |
| P1 Bravo | `50447350B0AA9A1C` | R95net. P1 SWD and UART. Both M0+ cores running, UID matched and uptime advanced. 20/20 final pings. |
| P2 Alpha on `5-1` | `A1257247063E2178` | R105 from `labs/apc-emulator 64061fdd9210`. Native CDC `BOOTSEL`, verify RP2350 ROM UID and flash. P2 UART verified under RAM diagnostics. Dormant SWD wake required. Both M33 access ports read the correct SRAM UID and 10/10 stable chip and CPU ID pairs each. |
| P3 Delta | `5044466888A8CC1C` | Halo104 → resident → Halo104. Use [P3 UART only](../bringup/update/README.md), preserve the first 64 KiB, USB disconnected. No install or upload session. Error counter went from 0 to 3 across recovery, then held at 3 for 20/20 correct ID replies. No overflow. |
| P4 Charlie on `3-1` | `50447350C057631C` | R95net. P4 SWD, two running M0+ cores with advancing uptime and matching UID. Native CDC `bootsel`, ROM UID, image verify, 5/5 USB and 20/20 final UART pings passed. |

The pinned Alpha file is `labs/apc-emulator/artifacts/APC-Live-R105-weact_r80.uf2`, SHA-256 `d36c614cc7a43cdfb33454f2ccfc689615622f42d2247d18ee897e6e2878f2a7`. Directed ROM verification matched before RAM execution and again after the final check. CDC reported Panic latched with playing, gates, voices, USB streams, host, speaker, audio OE and SD all zero. All clients closed, four bridges disabled, SWD deselected, queue and pending counts zero, OE and pull masks zero.

## Reproduce the checks offline

From `labs/probe-hub`, run `python3 -B r131/validate.py` to check the saved evidence. Run `bash r131/build.sh` to rebuild and check every UF2 block for SRAM placement and verify the three final image hashes. Neither command opens a device. Use Arm GCC 12.2.1, Ninja, CMake and the [R95 dependency cache](../r95/README.md).

| Location | Revision |
|---|---|
| `PICO_SDK_PATH` | `bddd20f928ce76142793bef434d4f75f4af6e433` |
| `build/tinyusb-next` | `dae3f9a366bfcddbf9dcf1b48d7500286a849539` |
| `build/Pico-PIO-USB` | `b186e36bea0f3bcc2ee94ca1fa81e7f71281443a` |

For an authorized recheck, the RAM-only `base-build/trace.uf2` under `build/r131` accepts LF-terminated commands over P2 at 115200 baud. Verify the matched ROM UID, pinned flash image and RAM-only file before directed `picotool load -v -x`. Check `id` for `build=R131 audio_oe=0`. Example `INPUT` returns the released pad readings. `HOST` selects PIO0 and `HOST1` PIO1. A line containing `!` ends the host window early. A successful discovery returns `END dev=3 configs=3 mounts=2` on this fixture. The separate `card-build/trace.uf2` adds the single fixed CMD0 check under `SD0`. Use it only with explicit reader clearance. The `base-build/r95.uf2` target reproduces R95g in RAM for comparison. The earlier `trace-v1` observations predate the configuration rereads and are retained as historical measurements.
