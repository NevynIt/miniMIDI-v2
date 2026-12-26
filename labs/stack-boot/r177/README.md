# Crossing on Waveshare 34641 · R177

WS34641-R177.uf2 is the offline board candidate for the existing Crossing player. R184 owns 1.5 integration. Only this top-level UF2 targets this board. No physical qualification.

## Panel guide

1. Intended setup after power qualification is a cold-attached unmodified red hub on native USB. Attach APC Key 25 mk2, one class MIDI piano, a supported stereo card and optionally a disposable FAT stick downstream. Leave the card output disconnected for initial testing. No SD or PC required.
2. Use only one qualified source on the second USB connector. Boot opens the bundled song stopped. Wait through steady blue boot, slow discovery pulses (2 Hz) and rapid loading bursts (5 Hz) to steady green. Boot lasts about a quarter second. Ready persists and means panel and card assigned. Storage and piano are optional.
3. Play and release a key on slot 1. Tap Shift then row 2 column 5 for Library. Top two rows select slots 1–8 and 9–16. Try slot 10 and Kit (row 3 column 6), bottom 8 to activate and bottom 1 to return. Bottom 6 selects alone and 7 unloads. Selection alone does not confirm allocation. Free a program if all three pages are occupied. Six voices, seven factory programs and about 700 ms of writable tape fit this compact profile.
4. Record (93) toggles Panic and Resume at the next control poll. Panic discards unfinished recording. Only while paused, Play (91) requests Save As. Wait through the storage burst for paused again. Each save creates the next free CROSS00.MMP through CROSS99.MMP, syncs and checks the project by reading back. A failed file may remain. No overwrite, automatic restore, power-loss transaction or drive cache flush guarantee. Keep another copy.
5. Count short red flashes per 2.4 seconds. Two means missing APC after discovery, three missing supported audio, four assignment, queue or storage fault, five paused. Check downstream connections and free space. Restore the missing device, then pause and resume to retry a latched fault. Change root connections only powered down. GP16 WS2812 uses PIO1 SM0, brightness at most 7/255, one nonblocking update per 20 ms. Short storage bursts may be hard to see.

## Wiring assumptions and recovery

RP2350A ARM secure, unpartitioned 2 MiB flash, 520 KiB SRAM, 144 MHz, no PSRAM. GP4 MISO, GP5 CS, GP6 SCK and GP7 MOSI reserved for optional 3.3 V SPI0. SD driver excluded. GP12 D+ and GP13 D− support optional computer MIDI (two cables) and CDC on PIO0 SM0–2 DMA0. Charger-only startup never waits for enumeration. Fixed D+ pull-up can expose attach before startup. Firmware services reset but root hotplug remains unqualified.

Factory native sink CC is independent of that pull-up. Jill reports this hub ignores CC. No resistor changes. Shared 5 V means never combine supplies or allow hub backfeed. Budget board, hub, APC (500 mA descriptor), stick, piano, card, inrush and cable drop together. Actual demand and available source current unknown. Do not assume a PC port suffices. Before physical use verify routing, CC, VBUS protection and current against [board](https://docs.waveshare.com/RP2350-USB-C), [schematic](https://docs.waveshare.com/RP2350-USB-C/Resources-And-Documents) and [FAQ](https://docs.waveshare.com/RP2350-USB-C/FAQ). No local copies found offline. This build uses Jill's supplied profile.

For recovery with CDC available use bootsel or reboot. Watchdog interval 3.5 s. For independent ROM recovery disconnect all power and peripherals, hold BOOTSEL while connecting native USB alone to the computer, release and copy the audited UF2 to the ROM volume. Verify flash layout first. Boot and recovery have not been physically tested.

## Build record and replay

From this package run bash verify.sh in a fresh directory. It checks hashes, builds disconnected, runs muted host and Unicorn tests and compares the rebuilt UF2. Requires Linux, /opt/pico-sdk bddd20f928ce76142793bef434d4f75f4af6e433 including TinyUSB 86ad6e56c1700e85f1c5678607a762cfe3aa2f47 (FatFs source), Arm GNU, CMake, Ninja, GCC with C++20, Python 3 with Unicorn and Node. From labs/stack-boot/r177 in the originating Git checkout use the staged R166 tree at /mnt/data/miniMIDI-parity/R166 instead of base, then bash exchange.sh with JDK and Android host build prerequisites. The package includes R166 sources and pinned inputs without its unrelated firmware artifacts. Ignore older target instructions inside base.

R166 9ebe34ff61090d37f7a5d39d083ddde8d0280525 carries R163 4a34d03c4681 and R164 1b2d4337. Native ISO adapted from labs/usb-descriptors/usb-host/iso.c at a0b391536b349bbdb11109f650155819b3be411c. Android r170 tree at 121a2e1a6ea77d1d3e49c4926d4a2a26d7cf8838 supplies the 1.5 JNI reference. See results/board.txt and results/android.txt.

| Target | Observed offline | Remaining |
|---|---|---|
| Waveshare ARM | 330828 flash bytes, 443520 static SRAM, 56192 gap, 32768 stack. UF2 pages match linked bytes after excluding SDK E10 helper outside flash. Clean rebuild identical. | ROM loader compatibility, real stack peak and timing |
| M33 Unicorn | Application constructors, quiet, C4, release, mute, 1440-frame loop, overdub and exact Undo | SDK spinlocks, toolchain constructors, clocks and USB startup bypassed |
| Native and WASM | Shared six-check fixture, 59 events, exact PCM and project, five block sizes, Hybrid return | Host reference media exceeds compact tape budget |
| Android JNI host | Read simulated board generation 3 stopped with 9 events and take 2. Returned generation 4, exact 96000 frames including Undo | No handset or physical stick exchange |
| R172–176 | Reference host suite only. Board retains Panic, compact takes, slot controls and project exchange | Mobile lifecycle, longer takes and dynamic voices, trims, full 128 GM plus 8 kits, latest restore and chain controls require shared integration |

## USB limits

One hub and four downstream devices. APC 09e8:004e shares a MIDI endpoint pair for keys and panel feedback. First other cable-zero MIDI input takes piano role, with its own pair. MSC uses a bulk pair, LUN 0, 512-byte sectors. Audio requires the captured 001f:0b21 full-speed UAC1 alt 1 EP3 profile, 48 kHz stereo PCM16, 192 bytes/ms, 384 advertised, no feedback. No arbitrary card support. Hub interrupt plus shared EPX for ISO and bulk. Logical admission estimates six pipes, 4608 bytes scratch and 306931 of 900000 ns periodic allowance. At 144000 cycles/ms ISO polling can consume 340 us. Eight packet ring, two prefilled, starvation mutes. No measured SOF margin, drift, NAK contention or PIO interrupt coexistence.

Captured APC/card plus synthetic piano/storage traffic exercised binding, 110 lamp packets, 41 stereo packets, simultaneous PIO MIDI, storage read, stale detach rejection, Panic, resume and downstream reconnect. Separate 20000-frame scheduler test covers busy, wrap and missed service. Two 95627-byte saves passed CRC on memory-backed FatFs while paused. No claim of live streaming writes, physical MSC transport, electrical enumeration or real-time audio.
