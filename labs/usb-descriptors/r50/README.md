# R50 · WeAct USB roles and recovery

[Try the boot selector](https://ai.dweomyr.it/minimidi/usb-descriptors/#roles) · [Jill’s separate fixture](#separate-fixture-for-jill-and-r52) · [Final handback](results/watchdog.txt)

**USB-only stage complete. Physical host acceptance on hold.** The isolated RP2350 ran the PC-facing device and the idle PIO host together. Four MIDI cables, the read-only drive and serial recovery worked. Each two-second stereo run was one packet short going to the board. No sound was produced.

## Measured on 3-3 only · 20 December 2026 UTC

The chip ID, boot ROM, 16 MiB flash size, unpartitioned layout, installed 57,344-byte application digest and confirmed 150 MHz `fm33` matched the [R36 handback](../../dsp-vm/r36/results/handback.txt) at `cd2d6fa`. The physical PCB revision and external RAM remain unverified. R50 used only internal SRAM on the QFN80 RP2350, running at 120 MHz for PIO. The YDs, their hub, probe, SD and user media were untouched.

| Check | Result |
| --- | --- |
| Boot | USB RAM image, 16 high GP27 samples in 8 ms. Native device on root 0. PIO host on root 1, 451 timer ticks in 451.2 ms, zero mounted devices. No downstream wire traffic claimed. |
| Device | `cafe:4052` · 18 device and 503 configuration bytes matched. Linux bound eight interfaces to USB audio/MIDI, CDC ACM and USB storage. |
| MIDI | 2,376 + 2,384 exact note-on/off echoes across four cables. Zero reported drops. Each three-second MIDI run overlapped stereo and CDC polling. |
| Drive | Linux reported a read-only 768-sector snapshot, 384 KiB. 66 READ10 callbacks. No mount, write or real storage backing. The compiled FAT12 image includes [START.HTM](start.html). |
| Serial | INFO, KEEP, PORTS, STATS and endpoint counters. Rejected a prefixed reboot and discarded an overlong line. Closed, reopened, rechecked identity and issued BOOTSEL successfully. |
| Watchdog | [10.007 s with no serial client, 10.646 s with a forced interrupt-disabled stall](results/watchdog.txt). Measured from device discovery or stall acknowledgement until verified ROM, including host discovery time. |
| Exception | [One RAM launch](results/timeout.txt) missed the six-second discovery deadline. The harness waited for the matching ROM, verified the installed image and restored confirmed idle. Both fault cases then passed on retry. |
| Release | At **16:36:48 UTC**, address 89, original `fm33` still confirmed after 11 s. All handles and the exclusive lock closed. No flash write or backup. |

### Two full-duplex tests

| ALSA period | MIDI per cable | Board → PC | PC → board | OUT first to last |
| --- | ---: | ---: | ---: | ---: |
| [480 frames](results/period480.txt) | 594 | 2,000 packets | 1,999 packets | 1,997,998 µs |
| [48 frames](results/period48.txt) | 596 | 2,000 packets | 1,999 packets | 1,997,997 µs |

Stereo S16_LE at 48 kHz, 3,840-frame buffers. Both endpoints terminated in RAM. The PC received 96,000 silent frames each time. The board counted 95,952 in the other direction. Every counted packet held 192 bytes. Maximum inter-callback gap was 1,515 µs. No FIFO error or ALSA xrun appeared. **Exact OUT length failed twice.** The spans fit 1,999 consecutive packets. They do not locate the missing millisecond or prove a cause. Next check on an assigned fixture would compare a host transfer trace with first and last device callbacks.

An early attempt hit a busy ALSA capture device. Waiting three seconds after class binding and staggering endpoint opens by 120 ms avoided that error. The initial counter-only runs motivated the packet timing fields. All linked results use the same final image. Logs retain selected lines, including failures, with repeated pending polls and Python tracebacks abbreviated.

## Separate fixture for Jill and R52

**Keep the installed YD rig in service.** The [WeAct schematic](https://github.com/WeActStudio/WeActStudio.RP2350BCoreBoard/blob/main/HDK/RP2350B_SCH.pdf), [pinout](https://github.com/WeActStudio/WeActStudio.RP2350BCoreBoard/blob/main/HDK/RP2350B_PINOUT.png) and [bench guide](../../orchestration/rounds/R32-GUIDE.html) are the reference. Confirm revision, orientation and continuity on the actual spare before powering it. Never join adjacent header rows in a common breadboard strip.

| Fixture | First check | Evidence still needed |
| --- | --- | --- |
| Removable adapter | GP27 on H2.27 to verified ground on H2.1 or H2.2 via a separate shunt. **H2.28 is GP28. Never short H2.27 to H2.28.** Leave KEY for Panic. | Open and grounded readings at power-up, stable role until reset, safe recovery for ambiguous input. |
| Open · native PC + PIO host | Separate self-powered hub. Proposed GP16 D+ on H1.22, GP17 D− on H1.23, common ground on H1.3 or H1.4. Omit the upstream 5 V lead. Check isolation, cable polarity and backfeed with either side unpowered. | Power the hub first, then repeat board first. Require fresh hub and APC enumeration without upstream VBUS. Check unplug and reattach, real pad input, separate LED reply and PC serial recovery under load. If the hub requires VBUS sensing, hold for a qualified interface. |
| Grounded · native host | PC disconnected. Verify independent supply, current limiting, reverse-current protection and a qualified USB-C host role solution first. R3/R4 are 5.1 kΩ CC pull-downs. Check U2 between VBUS on H1.1 and +5 V on H1.2. The jumper alone cannot change those electrical roles. | On an approved normal boot, verify native hub and APC, both power orders and undriven GP16/17. Confirm recovery overrides the grounded request. Reopen GP27 with power off, return to PC device mode and prove CDC BOOTSEL again. |

Provide independent SWD or physical ROM access on the separate fixture. A native host has no PC serial port. A normal boot of this same firmware needs approved boot packaging or a controlled debug launch on that fixture. **The tested RAM load deliberately inhibits native hosting over the PC cable.** An isolated 3-3 success does not clear R52 wiring.

## One firmware, one selector

- [roles.hpp](roles.hpp) decides once at startup. High selects device plus PIO. Only unanimous low on a normal boot can request native host. Mixed input, a fault, or low during PC loading leads to ROM. The [live page](../web/app.js) runs that C++ decision compiled to WebAssembly. It simulates the selector only and never requests board access.
- [main.cpp](main.cpp) uses the [R33 recovery pattern](../../dsp-vm/r33/RECOVERY.md). ROM arms a 10 s BOOTSEL watchdog before USB initialization. Native device KEEP grants 30 s of foreground reloads while mounted and seeing recent PIO ticks. A stall prevents reload. The fault command is confined to this trial. BOOTSEL drains a serial reply before ROM. The installed image remains unchanged.
- [CMake](CMakeLists.txt) and [hosts.c](hosts.c) link both host backends behind a single TinyUSB host stack. PIO uses GP16/17, PIO0 and DMA 7. The VIA hub descriptor request follows [Probe Hub’s RP2040 result](../../probe-hub/docs/quiet-bench-results.md). That earlier success is precedent only. The APC handler targets 09e8:004e panel cable 1. Its gesture and LED paths await hardware. The [TinyUSB configuration](tusb_config.h) reserves slots for six non-hub devices, three hubs and four MIDI interfaces. Actual capacity is unmeasured. USB audio and storage are device-side functions only in this trial.
- The lab’s [profile generator](../src/profile.cpp), [read-only disk](../pico-drive/disk.cpp) and [MIDI verifier](../host/probe.cpp) supply the composite device test. The PC sees a silent USB transport test. There is no synth, physical audio, microphone or playback route in this trial.

## Reproduce offline

From `labs/usb-descriptors`, with Pico SDK 2.1.1, Arm GNU 12.2.1, CMake/Ninja and the lab toolchain. The build extracts the pinned source commits from Git clones named `tinyusb-next` and `Pico-PIO-USB` under `PROBE_CACHE`. It defaults to Probe Hub’s local build cache. No external checkout is modified.

```sh
bash r50/build.sh
python3 -B r50/session.py
bash r50/selector.sh
python3 -B r50/check.py
make test
```

The no-argument session checks the SRAM UF2 only. The test image has 89,856 payload bytes, an initial stack at 0x20082000, a guarded 4 KiB main stack and BSS ending at 0x2001b3e0. The image digest is `99e1e94f9baa302e8769aa44baf4e4733a2f503c3432c707215e3f36716c0ce2`. No PSRAM or CPU headroom measurement was made.

For browser regression, run [page.py](page.py) with the running USB lab base URL in a Playwright environment. The test rejects API requests, compares served assets, checks all nine boot/jumper combinations at 13 widths and verifies the Labs link. Use `bash r50/selector.sh --update` after changing the selector.

The [physical harness](session.py) requires a matching live R50 assignment and the R36 board. The archived claim cannot start new work. It checks the serial number, controller, address, app digest, ALSA ownership and STOP, uses the [R33 scoped loader](../../dsp-vm/r33/board.py), and restores verified idle before reporting transfer count failures. Only Jill can resume physical work.
