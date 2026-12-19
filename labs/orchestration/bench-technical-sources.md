# Technical checks for the three-board bench

**Use SWD to install firmware and the target UART to talk to a running instrument.** The page can live on a different device from the instrument. These are source checks and proposed tests. No boards were accessed for this note.

## Before the first three-board test

Follow the [photo-oriented drawing](../probe-hub/docs/bench-physical.svg) at [8388ba6](https://github.com/NevynIt/miniMIDI-v2/commit/8388ba6e60d7082882f51c13eafe999c1f2f4d7d) and the [USB power holds](../probe-hub/docs/bench-build.md#supply-and-usb-connections). The [last recorded handback](../probe-hub/docs/commissioning.md#handback) was on the original hub profile. Confirm the [long-edge sides profile](../probe-hub/docs/operations.md#long-edge-wiring-and-yd-roles) before connecting slots 2 and 3.

| Offline finding | What it changes |
| --- | --- |
| The [test runner](../probe-hub/tests/hil.py#L30-L76) sets a fixed ELF for flashing, symbols and peer readback. The [stream test](../probe-hub/tests/streams.py#L235-L259) uses the same ELF. | The original test image covers 8,192 bytes after sector padding. The role-aware YD image covers 20,480. Mixing fixtures can fail a peer comparison or replace the role responder. Select one image consistently, or run the original suite separately and restore the YD image. |
| The [offline suite](../probe-hub/tests/offline.sh) passed here, including 30 Python tests. The recorded [three-port USB run](../probe-hub/docs/commissioning.md#three-usb-streams-without-serial-wires) used internal loopback. | Test all three physical pairs with IDs, sequence numbers and checksums. Require no lost peer traffic while the selected target halts. Verify the selected target recovers. |
| The [container](../environment/compose.yaml) exposes selected USB, serial and sound devices without a video-device mount. | Try host-side webcam stills with a run ID on the OLED and a dim walking pixel. Match each frame with the UART event. Leave timing measurements to electronic instruments. |

## Can a target keep its USB port free?

| Route | What the hardware and code support |
| --- | --- |
| SWD on either chip | A powered target needs SWCLK, SWDIO and common ground. The PC connects to the probe. OpenOCD can program, verify and reset via [CMSIS-DAP](https://www.raspberrypi.com/documentation/microcontrollers/debug-probe.html#standalone-program-upload). Use the matching [RP2040](https://github.com/raspberrypi/openocd/blob/3c89be3cfd206b7cc95b8e6565812b918619a059/tcl/target/rp2040.cfg) or [RP2350](https://github.com/raspberrypi/openocd/blob/3c89be3cfd206b7cc95b8e6565812b918619a059/tcl/target/rp2350.cfg) support. RP2350 [OTP policy can disable debug](https://github.com/raspberrypi/pico-sdk/blob/2.1.1/src/rp2350/hardware_regs/include/hardware/regs/otp_data.h#L346-L360). |
| RP2040 ROM | [Cold boot selects flash or USB](https://github.com/raspberrypi/pico-bootrom-rp2040/blob/ef22cd8ede5bc007f81d7f2416b48db90f313434/bootrom/bootrom_main.c#L242-L254). A blank board has no UART installer on GP0/1. |
| RP2350 ROM | [BOOTSEL and QSPI SD1](https://github.com/raspberrypi/pico-bootrom-rp2350/blob/c6cdb1711f32c3e34faaebd58618a6d096dbd52e/src/main/arm/varm_boot_path.c#L779-L826) select the boot path. UART0 uses [QSPI SD2 TX and SD3 RX](https://github.com/raspberrypi/pico-bootrom-rp2350/blob/c6cdb1711f32c3e34faaebd58618a6d096dbd52e/src/main/arm/varm_nsboot.c#L348-L373). Its [1 Mbaud 8N1 protocol](https://github.com/raspberrypi/pico-bootrom-rp2350/blob/c6cdb1711f32c3e34faaebd58618a6d096dbd52e/src/nsboot/nsboot_uart_client.S#L6-L91) reads, writes and launches an SRAM image. Persistence needs a flash writer. The [bench UART](../probe-hub/src/yd_bench.hpp) uses GP0/1 and the [bridge](../probe-hub/src/bridge.cpp#L199-L215) caps rates at 460,800. |

**Hub limit.** The [managed programmer](../probe-hub/docs/operations.md#fixed-slot-programming) uses an RP2040 SRAM helper, flash UID, 2 MiB limit and [chip-specific reset](../probe-hub/host/target.py#L25-L31). Only the [original single target](../probe-hub/docs/verification.md) has physical SWD evidence here. Add a separate RP2350 path with chip, image and identity checks. The [SDK board ID](https://github.com/raspberrypi/pico-sdk/blob/2.1.1/src/rp2_common/pico_unique_id/include/pico/unique_id.h#L50-L60) comes from flash on a normal RP2040 build and OTP on RP2350.

**Optional firmware updates on GP0/1.** Install a loader first via SWD. Reserve an inactive image slot and recovery metadata outside the file volumes. Verify board, length and digest before trial boot. Require a health acknowledgement or fall back. RP2350 offers [explicit image acceptance](https://github.com/raspberrypi/pico-sdk/blob/2.1.1/src/rp2_common/pico_bootrom/include/pico/bootrom.h#L878-L910). Keep SWD recovery and exercise interrupted writes and failed boots.

On a 2 MiB target, [Studio’s 947,668-byte RP2040 build](../usb-descriptors/STUDIO.md#what-fits) rounds up to 928 KiB per image with 4 KiB sectors. Two such slots and [64 KiB of boot records](../usb-descriptors/studio/CONTRACT.md#storage) leave **128 KiB** for the loader, metadata, files and future growth. This is a sizing example.

**Second Zero.** The [red hub](../probe-hub/docs/bench.svg) belongs to C. C needs to bridge its UART to a downstream USB device. Start with device identity and a version query. The [host experiment](../usb-descriptors/USB-HOST.md) currently focuses on MIDI and audio.

For firmware, try the same application installer or implement the [RP2040 USB PICOBOOT host protocol, §2.8.5](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf#page=144) on C. Prove matching after re-enumeration before any write. The second Zero has no direct SWD connection in this plan.

## Where does the editor run?

- **On the PC, delivered by the target.** [Studio](../usb-descriptors/STUDIO.md) already ships `START.HTM` on a read-only USB mass-storage drive. The browser runs the editor and sends commands over USB serial.
- **Through the Zero.** Open a local or hosted copy and select an enabled target UART. The [current Zero](../probe-hub/src/usb_descriptors.c#L42-L56) exposes debug, control and three serial bridges. A drive on the Zero would add a USB function. Keep static assets in flash and [recheck RAM and USB endpoint budgets](../probe-hub/docs/architecture.md#linked-resource-budget).
- **Actual HTTP.** [TinyUSB's lwIP example](https://github.com/hathach/tinyusb/tree/86ad6e56c1700e85f1c5678607a762cfe3aa2f47/examples/device/net_lwip_webserver) adds USB networking. Test OS drivers and addressing separately. Keep [probe management off HTTP](../probe-hub/AGENTS.md).

[Web Serial](https://serial.spec.whatwg.org/#serial-interface) requires a secure context. Prefer HTTPS or localhost. [Local file trust varies](https://www.w3.org/TR/secure-contexts/#is-origin-trustworthy). Open the [port picker on a click](https://developer.chrome.com/docs/capabilities/serial) so the user can grant access. [USB filters](https://serial.spec.whatwg.org/#serialportfilter-dictionary) cannot distinguish four ports sharing one VID/PID. Require a harmless application handshake with ID, role and protocol version before edits, including after reconnect.

**Reuse the upload path.** [Studio](../usb-descriptors/studio/console.js#L219-L248) sends `upload`, offset-tagged hex `chunk` requests, `install`, then `status`. Slots 1–4 take up to 2,048 bytes of VM code each. Slot 5 accepts up to 1,536 ASCII bytes of Lua and [runs it on installation](../usb-descriptors/studio/sessions.cpp#L84-L107).

The [YD fixture](../probe-hub/src/target.cpp#L55-L105) handles role queries and test frames. Adapt Studio to target UART0 with bounded requests and checksum verification. At 115,200 baud 8N1, sending 2,048 bytes as hex takes about 356 ms before headers and replies. Keep file storage, execution and boot selection separate.

## Boot and peer discovery

1. Start diagnostics with shared outputs released. The [YD fixture](../probe-hub/docs/operations.md#long-edge-wiring-and-yd-roles) samples GP27/GP26 twice. Codes `00`, `10`, `01` mean A, B, C. Two open straps or inconsistent samples give diagnostics. The role never authorizes a flash write.
2. Check roles on independent UARTs before enabling clocks. A shared [I²C acknowledgement](https://www.nxp.com/docs/en/user-guide/UM10204.pdf#page=17) cannot count responders. On the [bench](../probe-hub/docs/bench-build.md#one-image-three-hardware-roles), A should verify B and C at 7-bit addresses `0x31` and `0x32`.
3. The [PCB stack](../../docs/firmware-research/05-hardware-and-processing-nodes.md#board-profiles-and-repeated-hardware) needs branch, height and descriptor discovery. The [TCA9546A](https://www.ti.com/lit/ds/symlink/tca9546a.pdf#page=14) applies selection after STOP. Select one branch at a time where addresses repeat.
4. [Commission over I²C](../../docs/firmware-research/08-tdm-peer-transport.md#ordering-and-addressing). Read back the lane map and epoch. Verify frame sync before arming at an agreed frame. A rebooted peer listens until reassigned.

## Audio and messages on one clock

The [proposed frame](../../docs/firmware-research/08-tdm-peer-transport.md#physical-bus-and-frame) uses 48,000 frames/s × 8 slots × 32 bits = **12.288 MHz**. Start with one writer per lane, A/B/C on D0/D1/D2, D3 idle. Put left/right PCM16 high in slots 0/1 and message fragments low. Keep [codec data separate](../../hardware/base-two-slot/interface/connector_pinout.csv).

- Two message words per frame give **192 kB/s per sender** before overhead. An [eight-word packet](../../docs/firmware-research/08-tdm-peer-transport.md#packet-sketch-for-the-bench) spans four frames, about 83 µs of wire time. Measure queue and render delays separately. Reserve note releases and clock traffic.
- Four-lane capture costs **6,144 bytes/ms** before unpacking. [Pico-PIO-USB](https://github.com/sekigon-gonnoc/Pico-PIO-USB/blob/0.7.3/README.md#resource-usage) claims all 32 instruction words in one [RP2040 PIO block](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf#page=306). A's [offline sketch](../probe-hub/docs/bench-budget.pio) uses 20 words and three state machines in the other. Test DMA starvation and clock loss. Release outputs independently of a stalled PIO `WAIT` before attempting shared writers.

## Writable files and read-only USB

Jill’s original [SD wrapper](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_SD.cpp#L133-L275) probes at startup. Its [MSC callbacks](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_MSC.cpp#L37-L102) report no medium during an internal mount. Use the existing [installation and activation decision](../orchestration/docs/adr/0004-install-before-activation.md) for a new file service. Storing a program should leave the playing instrument in place.

**Keep every mounted USB sector stable.** [TinyUSB write protection](https://github.com/hathach/tinyusb/blob/86ad6e56c1700e85f1c5678607a762cfe3aa2f47/src/class/msc/msc_device.c#L789-L800) rejects host writes. A host [assumes the medium stays unchanged](https://docs.kernel.org/usb/mass-storage.html). Internal writes could otherwise give it an old directory and new file contents.

| Layer | Proposed behaviour |
| --- | --- |
| Internal flash | Mount a reserved `/flash` region at startup behind [Lua's file provider](../lua-runtime/docs/guide.md#provider-and-image-boundary). With [littlefs](https://github.com/littlefs-project/littlefs#other-notes), stage files, sync or close them, then rename atomically. Preserve [Studio's boot records](../usb-descriptors/studio/CONTRACT.md#storage) at `0x1f0000` and `0x1f8000` where used. |
| Removable SD | Probe `/sd` on startup and insertion using [FatFs forced mount](https://elm-chan.org/fsw/ff/doc/mount.html). Invalidate handles on removal. Report missing, damaged or unsupported media and continue from flash. Avoid automatic formatting. [Sync recordings periodically](https://elm-chan.org/fsw/ff/doc/sync.html) to reduce [power-loss exposure](https://elm-chan.org/fsw/ff/doc/appnote.html). |
| USB export | Keep the [existing static FAT image](../usb-descriptors/pico-drive/disk.cpp) and browse live files via serial first. To show both volumes as drives, publish [two logical units](https://github.com/hathach/tinyusb/blob/86ad6e56c1700e85f1c5678607a762cfe3aa2f47/src/class/msc/msc_device.c#L321-L330) with frozen FAT views. Copy or pin file bytes as well as metadata. Refresh after eject and remount. If space runs out, keep the old view or report the medium unavailable. |

[SDK flash operations](https://github.com/raspberrypi/pico-sdk/blob/2.1.1/src/rp2_common/hardware_flash/include/hardware/flash.h#L17-L83) erase 4 KiB sectors and program 256-byte pages. [Coordinate both cores and interrupts](https://github.com/raspberrypi/pico-sdk/blob/2.1.1/src/rp2_common/pico_flash/include/pico/flash.h) and stop DMA reads from flash while execute-in-place is unavailable. Start with audio stopped. Test interrupted saves and repeated host reads during serial uploads before promising uninterrupted playback.
