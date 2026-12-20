# R80 · WeAct Studio preview · 20 December 2026

[Download the kit](../artifacts/miniMIDI-WeAct-Studio.zip) · [Play and update](README.md) · [Live lab](https://ai.dweomyr.it/minimidi/usb-descriptors/#weact) · [Test output](evidence.txt)

**Offline acceptance passed.** The UF2 targets Jill’s unpartitioned 16 MiB WeAct RP2350B, ARM-S. This round used no hardware. All music was rendered to memory or a browser sink of type `none`. Neither the PTYs nor the native model execute the ARM instructions. No CPU, real-time serial throughput, electrical or audible result is claimed for this board.

## What shipped

One USB device firmware incorporates [R08](../r08/README.md) without a host role, jumper switch, SD dependency or PSRAM assumption. The drive, browser controls, Lua, sequencer, patchbay, DSP-VM and MIDI use the Studio paths. [The main loop](../firmware/device.cpp) recognizes explicit maintenance lines alongside ordinary CDC commands. UART0 runs independently of USB mounting. The two ports share one update transaction. BEGIN stops the set and suspends normal commands and MIDI input during the transfer.

| File or region | Observed result |
|---|---|
| Installer | 5,963,776 bytes, 11,648 RP2350 ARM-S UF2 blocks |
| Selector | 8,756 bytes at 0x10000000, plus a checked label at flash offset 0xdf00 |
| Slot A / B | 1,455,736 / 1,455,744 raw bytes. Two physical links of the same program, each padded to 1,458,176 bytes |
| Flash budget | 356 × 4 KiB per update. 507,904 bytes spare per slot |
| Linked SRAM before runtime allocations | 310,288 / 310,280 bytes from `__end__` to `__StackLimit` |
| Read-only drive | Both 1,966,080-byte FAT12 volumes matched. START.HTM is 768,770 bytes and matches the live Studio file |
| UART | 115200 8N1. DATA frames alone take 254 s at line rate, before erase, programming and replies |

[The selector](loader.cpp) checks both manifest records and prefers the newest eligible image. Each journal has a header, an attempt marker and a separate confirmation page. The slot number, generation, length and SHA-256 are covered by a CRC. A first boot consumes the attempt before the jump. A torn attempt is spent. Only an entire health page confirms. A failed trial falls back on the next boot. If neither slot qualifies the ROM drive is requested.

```text
Flash offsets, end exclusive
000000   fixed selector                 00e000
00e000   A and B records, 4 KiB each   010000
010000   A                              1f0000
1f0000   two existing Studio saves      200000
200000   unused                         210000
210000   B                              3f0000
```

[The packer](pack.py) emits only the used addresses. The initial copy places confirmed images A/1 and B/0. Neither serial link can replace the fixed selector. The UF2 omits the optional absolute write for [RP2350-E10](https://datasheets.raspberrypi.com/rp2350/rp2350-datasheet.pdf#page=1352) because this target has no partition table. That workaround can erase the final sector on A2. The flash target follows the earlier [R50 inventory](../r50/README.md). Its host trial stays held.

## Test evidence

- **Firmware.** Pico SDK 2.1.1 cross-build and file-only picotool inspection identified miniMIDI WeAct Studio R80. Picotool reads the selector at the boot address. A relocated slot alone is not a standalone boot file. Independent objcopy, vector, identity, manifest and payload checks covered both linked ELFs. The two app binaries contain the exact tested Studio pages, Lua setup, Harmony patch and Afterglow project.
- **Two serial paths.** The production [uploader](upload.py) used pyserial on two OS pseudo-terminals. The C++ [flash model](sim.cpp) uses the firmware [line protocol](protocol.hpp), [image validation and selector](image.hpp), and SDK mbedTLS SHA-256. A changed byte in every inactive sector forced a full replacement each time. CDC selected B/2, UART selected A/3. Both verified the exact post-reboot board, generation, slot and SHA. Both also handled status, abort, reboot, a truncated previous line and a ROM request. Selector and saved-project sentinels stayed unchanged.
- **Faults.** The host refused 15 damaged UF2 cases. Both receiver paths rejected a wrong UID, active slot, wrong origin, wrong length, duplicate offset, malformed CRC, incomplete data, damaged flash, changes after VERIFY and a competing port. A torn sector, manifest, attempt or confirmation left the previous image selectable. Both bad images selected the ROM path. The native fault tests also passed with AddressSanitizer and UndefinedBehaviorSanitizer.
- **Recovery.** A 10 s timed ROM reboot protects startup before application constructors. During trial it requests normal boot for rollback. Confirmation requires 2 s of foreground service, a working engine, initialized USB stack, UART and audio heartbeat younger than 250 ms. A service gap of 250 ms restarts that window. Once confirmed, missed heartbeats or stalled foreground stop watchdog refresh and the destination is BOOTSEL. Tests exercise these decisions. The physical watchdog, DTR, flash controller and IRQ timing remain untested here.
- **Music.** Native and WASM rendered matching stereo checksums for all six sets over 11,761,664 frames at 48 kHz. The R07 comparison matched 1,940 ordered events and 194 Synth B messages. An edited Tide at 133 BPM started on note 66. Eight rejected Lua setups preserved playback.
- **Browser.** Chromium fetched the served assets over the container address, compared all four downloads byte for byte and checked navigation, six playing tips, both command paths and 13 viewport widths. The same START.HTM opened from disk with no serial, MIDI or media devices available. Its embedded WASM played all six sets into an explicit silent sink. Afterglow reached bar 2 and Stop all stopped the set.

## Reproduce from labs/usb-descriptors

Use the lab’s existing Arm, Pico SDK, CMake, Ninja, Emscripten, C++20, Node, Python 3 and pyserial setup. The Linux tests create temporary PTYs only. The live page test needs the lab’s Playwright Chromium installation.

```sh
bash r80/build.sh
picotool info -a artifacts/miniMIDI-WeAct-Studio.uf2
bash r80/check.sh
make web
# Only if the workbench is not already running
python3 host/server.py --offline --bind 0.0.0.0 --port 8111
```

In a second terminal run the following against the existing static service.

```sh
ip=$(hostname -I | awk '{print $1}')
PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python r80/page.py "http://$ip:8111"
```

## Handoff

Use `!R80 INFO` plus LF. A factory image should return `R80 INFO board=WeAct-RP2350B uid=<16 hex digits> slot=A gen=1 len=1458176 sha=<64 hex digits> confirmed=1 busy=0`. Busy values 1 and 2 mean CDC and UART. [BEGIN, DATA, VERIFY and ACTIVATE](protocol.hpp) use decimal byte counts, hexadecimal payload, CRC-32 per 4 KiB sector and the padded image digest. Every sector is read back before ACK. The receiver checks the full image again before publishing the candidate. A 15 s idle timeout releases ownership. This protocol is a local preview for trusted images.

Prior inputs were USB [R08](../r08/README.md) at 68a258cb8d29, DSP-VM R33 at 970a598ddd2c for the delayed ROM guard, Lua R43 at 0bf8326e4251 for RX initialization and independent framing, and Stack Boot R73 at a917680e32aa for sector acknowledgements. R41 informed the vector handoff. The RP2350 vectors start at the slot base. The dedicated UART pins are confirmed from the [drawings linked in the guide](README.md).

**Physical follow-up for Jill.** First check the STUDIO drive, serial and both MIDI ports, Afterglow on separate speakers and a six-note Glass Tide chord. Then try the same UF2 over CDC and over UART with board USB data absent. Check the returned UID and generation, the serial BOOTSEL drive and preserved saves. Actual reset timing, UART signal integrity, flash interruption and watchdog recovery need controlled board tests before release.
