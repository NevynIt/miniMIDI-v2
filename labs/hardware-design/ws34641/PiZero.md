# RP2040-PiZero from the setup wizard

[Check the PiZero](https://ai.dweomyr.it/minimidi/configurator/hardware-design/wizard.html?items=pi2040-1&goals=synth,bridge,seq,monitor,host,pc,usb,sd,stream,expand#piCheck) · [Firmware Designer](https://ai.dweomyr.it/minimidi/apc-emulator/standard/planner.html?plan=build) · [Board Live](https://ai.dweomyr.it/minimidi/configurator/hardware-design/board.html)

## Check the connections

1. Use **J1** for the computer. **J2** is the PIO USB host on GP6/7. Connect a MIDI keyboard directly or via an external USB hub. Leave the microSD in its onboard socket. A USB sound card is optional.
2. Disconnect other serial sessions, including Native modules and Board Live. In **2 Board** select the stock Waveshare RP2040-PiZero. Choose **Check connected hardware** and select its serial port. A performance image with the check protocol can answer immediately.
3. An idle MM2 receiver can identify its chip and restart in BOOTSEL. It lacks the host and SD drivers. If detected, use **Download RAM check UF2**, then **Restart MM2 in BOOTSEL**. Copy that file to **RPI-RP2**. When the drive disappears, repeat the check using **miniMIDI PiZero RAM check**. Power cycling restores the installed flash image. A temporary MM2 group will be lost on restart.
4. Press a key during the 15-second listening period. Look for an external hub, the expected port and USB product name or vendor/product IDs, and a fresh note on the expected channel. A MIDI input is still detectable when it sends no notes. These events are observed before rack filtering. A direct keyboard connection has no hub. Stop listening to free the serial port early.
5. The SD result distinguishes initialization failure, a card that failed its first sector read, and a successful read with CRC16. The check runs on request and can pause audio. It calls the [R137 read-only driver](../../stack-boot/r137/card.c) on SPI0 with SCK GP18, MOSI GP19, MISO GP20 and CS GP21. It sends no sector data to the browser. Filesystem validation, sample indexing, streaming, DAC playback and audio quality are outside this check.

The [wizard](../../../configurator/web/hardware-design/check.mjs) reuses the native serial connection. It requests a port only after a click. It sends `id`, then `scan` only for an identified PiZero check or rack image, and polls `check` without repeating the SD read. The separate BOOTSEL button verifies the same idle MM2 UID and requires confirmation. The RAM build uses the same [USB host](host.cpp) and [report](check.hpp) as the musical firmware. Its PC interface is serial only. The musical firmware keeps the MMR1 stream separate from these line requests.

## Build the instrument

* Keep USB audio out to DAC selected if desired. It enables the host path for a compatible 48 kHz stereo UAC1 adapter. The rack can run without one. For the computer, J1 provides stereo 48 kHz USB audio capture using the R163 descriptors and a separate mono monitor via **Board Live → Enable sound**. Avoid monitoring both together.
* Choose a supported MIDI surface and a sound. The layer count controls how many sound programs can play together on a note. The MPK pad split can add a separate Kit on channel 10. The reference keyboard uses channel 1, knobs CC 1–8, and note mode on the pads. Check the actual preset.
* Open **Firmware Designer → Firmware → Build → Rack → MIDI controls**. Choose the source, channel, CC and destination for each mapping. The same CC on another source is independent. A program destination changes one layer, an insert switches at 64 and parameter cables use the destination range. Each assignment is an editable CC module. Save the firmware project to retain it. Existing unscoped CC modules keep their previous behavior.
* Choose **Build performance firmware** in the wizard or build the edited project in Firmware Designer. The installable UF2 contains the linked C++ rack. Installing it through J1 replaces MM2 in flash. If a RAM check is running, return to MM2 by power cycling, or enter BOOTSEL with BOOT held at connection. Choose **Download performance UF2** and copy it to RPI-RP2, or use **Write to BOOTSEL drive** where supported.
* **Board Live** assigns a connected MIDI cable to an input included in the running rack. These port assignments are session settings. The firmware supports one external hub and up to seven downstream USB devices, with seven MIDI interfaces and a shared pool of 24 PIO endpoints. A sound card occupies a device position. Complex devices, bandwidth and the hub can reduce usable capacity.
* With **Bridge MIDI**, PC port 1 carries rack MIDI and its return goes to the first writable interface. PC ports 2–8 carry direct traffic per interface, with a selectable cable. Turning off the bridge leaves the music, serial monitor and stereo capture paths available. MMR1 uses label 127 for a port description. Buses 11 and 12 select the direct cable and rack input. The device generation guards against applying a selection after removal. Each input releases its own held notes.

## Software evidence and remaining work

The wizard and Firmware Designer generated byte-identical 217,088-byte UF2 files for the reference rack. This fixture has 19 program choices, three simultaneous registers, a separate Kit, APC Key 25 mk2, MPK mini mk3, Circuit Tracks, MicroFreak, generic MIDI, a bridge, Live Steps at 108 BPM, filter, Drive, Echo and Room. The planner places the output 46 µs past the 666.7 µs deadline before adding the five CC mappings. The linked image has 4,152 bytes free at that point. A successful link establishes fit only. Measure worst-case timing and audio dropouts with the intended devices.

Adding five source-specific mappings produced a 221,696-byte UF2. The RP2040 SRAM allocation used 45,056 bytes for modules, 28,672 for buffers, 83,344 for state and 110,592 for services. This leaves 2,672 bytes of the 270,336-byte plan unallocated. The code pool and track history remain configurable. The stock Pico plan from an earlier wizard tab is recognized on import and upgraded to the PiZero defaults. Review the memory tab when importing an older project.

The ARM replay uses simulated USB, storage and queue calls. It exercises the linked image, fresh note reporting, keyboard removal, SD error classification, controller isolation, the bridge and capture without a DAC. The RAM-only file contains only RP2040 SRAM addresses. Browser checks use software serial ports. No physical PiZero recognition, sample playback, USB audio quality or sustained polyphony result is claimed.

### Reproduce

Use the [shared toolchain and local web origins](README.md#architecture-and-replay). Regenerate the browser bundle with `node labs/hardware-design/bundle-stage.mjs` after changing shared transport code. From the repository root run

```sh
lab=labs/hardware-design/ws34641
out=$(mktemp -d)
ram=$(mktemp -d)
WS_PIZERO=ON bash "$lab/build.sh" "$out"
WS_PIZERO=ON PICO_NO_FLASH=ON bash "$lab/build.sh" "$ram"
cmp "$out/mpk_host.uf2" labs/apc-emulator/web/standard/designer/rp2040-pizero.uf2
cmp "$ram/mpk_host.uf2" configurator/web/hardware-design/rp2040-pizero-check.uf2
python3 "$lab/replay.py" "$ram" "$ram/mpk_host.uf2"
node "$lab/check.cjs"
PIZERO=1 PIANO_OUT="$out/Three" node "$lab/from-scratch.cjs"
node "$lab/controls.cjs" "$out"
python3 "$lab/replay.py" "$out" "$out/Mapped.uf2" "$out/Mapped.pcm" --mapped
PIZERO=1 node "$lab/browser.cjs" "$out/Mapped.pcm"
node "$lab/install.mjs"
node "$lab/memory.mjs"
node labs/hardware-design/web-midi-browser.cjs
```

Also rebuild both RP2350-USB-C templates with WS_PIZERO off and WS_PIO_HOST set to ON and OFF in distinct directories. Keep the hardware wizard, Board Live, generated bundle, native transport, planner, Firmware Designer and matching templates together. A previous firmware image does not gain these capabilities when a page is refreshed.
