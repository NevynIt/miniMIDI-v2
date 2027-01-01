# RP2040-PiZero from the setup wizard

[Check the PiZero](https://ai.dweomyr.it/minimidi/configurator/hardware-design/wizard.html?items=pi2040-1&goals=synth,bridge,seq,monitor,host,pc,usb,sd,stream,expand#piCheck) · [Firmware Designer](https://ai.dweomyr.it/minimidi/apc-emulator/standard/planner.html?plan=build) · [Board Live](https://ai.dweomyr.it/minimidi/configurator/hardware-design/board.html)

## Install once

Open [Goals → Set up a board · Resident loader](https://ai.dweomyr.it/minimidi/configurator/hardware-design/wizard.html#loader) in a browser with Web Serial. Select the board and download the loader UF2. For a connected, idle MM2 receiver, use **Restart receiver in BOOTSEL**. Otherwise hold BOOT while connecting the data cable. Copy the file to **RPI-RP2** once. This replaces the previous flash firmware and clears the startup rack. The card remains untouched.

| Board | Profile | Connections |
| --- | --- | --- |
| Waveshare RP2040-PiZero | `rp2040-pizero` | Native USB on J1, PIO host on J2, SPI microSD |
| Waveshare RP2040-Zero or Raspberry Pi Pico | `rp2040-usb` | Native USB only, MIDI from the computer, no host or SD wiring |

Both profiles provide serial, Board Live and 48 kHz USB audio capture. The loader waits silently without a rack. Connect one serial client at a time. Close Board Live before browsing the card, checking hardware or loading a rack. A browser refresh cannot change installed firmware.

## Check the connections

1. Use **J1** for the computer. **J2** is the PIO USB host on GP6/7. Connect a MIDI keyboard directly or via an external USB hub. Leave the microSD in its onboard socket. A USB sound card is optional.
2. Disconnect other serial sessions, including Native modules and Board Live. In **2 Board** select the stock Waveshare RP2040-PiZero. Choose **Check connected hardware** and select its serial port. A performance image with the check protocol can answer immediately.
3. The resident loader can check the hardware before any instrument is installed. The old MM2 receiver needs the loader above. An optional RAM-only check remains available if you need to preserve the old receiver for a session.
4. Press a key during the 15-second listening period. Look for an external hub, the expected port and USB product name or vendor/product IDs, and a fresh note on the expected channel. A MIDI input is still detectable when it sends no notes. These events are observed before rack filtering. A direct keyboard connection has no hub. Stop listening to free the serial port early.
5. The SD result distinguishes initialization failure, a card that failed its first sector read, and a successful read with CRC16. The check runs on request and can pause audio. It calls the [R137 read-only driver](../../stack-boot/r137/card.c) on SPI0 with SCK GP18, MOSI GP19, MISO GP20 and CS GP21. It sends no sector data to the browser. Filesystem validation, sample indexing, streaming, DAC playback and audio quality are outside this check.

The [wizard](../../../configurator/web/hardware-design/check.mjs) reuses the native serial connection. It requests a port only after a click. It sends `id`, then `scan` only for an identified PiZero check or rack image, and polls `check` without repeating the SD read. The separate BOOTSEL button verifies the same idle MM2 UID and requires confirmation. The RAM build uses the same [USB host](host.cpp) and [report](check.hpp) as the musical firmware. Its PC interface is serial only. The musical firmware keeps the MMR1 stream separate from these line requests.

## Build the instrument

* Keep USB audio out to DAC selected if desired. It enables the host path for a compatible 48 kHz stereo UAC1 adapter. The rack can run without one. For the computer, J1 provides stereo 48 kHz USB audio capture using the R163 descriptors and a separate mono monitor via **Board Live → Enable sound**. Avoid monitoring both together.
* Choose a supported MIDI surface and a sound. The layer count controls how many sound programs can play together on a note. The MPK pad split can add a separate Kit on channel 10. The reference keyboard uses channel 1, knobs CC 1–8, and note mode on the pads. Check the actual preset.
* Open **Firmware Designer → Firmware → Build → Rack → MIDI controls**. Choose the source, channel, CC and destination for each mapping. The same CC on another source is independent. A program destination changes one layer, an insert switches at 64 and parameter cables use the destination range. Each assignment is an editable CC module. Save the firmware project to retain it. Existing unscoped CC modules keep their previous behavior.
* Choose **Build performance firmware** in the wizard or **Build** in Firmware Designer. Choose **Load rack over USB** and confirm the trusted build to start it immediately in RAM. The startup image returns on reset. To change it permanently, copy the performance UF2 to RPI-RP2 in BOOTSEL. A performance UF2 also contains the resident loader.
* **Board Live** assigns a connected MIDI cable to an input included in the running rack. These port assignments are session settings. The firmware supports one external hub and up to seven downstream USB devices, with seven MIDI interfaces and a shared pool of 24 PIO endpoints. A sound card occupies a device position. Complex devices, bandwidth and the hub can reduce usable capacity.
* With **Bridge MIDI**, PC port 1 carries rack MIDI and its return goes to the first writable interface. PC ports 2–8 carry direct traffic per interface, with a selectable cable. Turning off the bridge leaves the music, serial monitor and stereo capture paths available. MMR1 uses label 127 for a port description. Buses 11 and 12 select the direct cable and rack input. The device generation guards against applying a selection after removal. Each input releases its own held notes.

## Choose sounds and samples

In **Music → Choose instruments per layer**, select instruments across categories, then use **+ Add layer**. Each of up to four layers gets its own list. The first layer starts on. In **Try & build**, choose a layer, then a sound. **Solo** plays it alone. **Layer** keeps other layers active and toggles the chosen sound on a second press. In APC Play A or Play B Voices, row four selects layers with its first four pads. Rows two and three show the focused list. The same compiled register commands control the web buttons and the panel. The shared list remains available.

Under **Samplers**, choose one or more modes. Each sample layer opens one WAV path. Use separate layers for different files. Select **Browse SD over USB** or enter a card-relative path. The file picker asks the board for directory entries. Choose a local copy for browser audio. The project saves the path, root key and memory allocation. It omits the local file. Reattach a copy in **Firmware Designer → Firmware → Build → Rack → microSD samples**. Memory → Other must cover the layers' sample allocations plus 1 KiB.

| Module | Behaviour |
| --- | --- |
| WAV keys | Preloaded, four voices, pitched from the selected root, short note-off release |
| WAV loop | Same tuning and voice count, repeats the entire sample while held |
| WAV one-shot | Plays to the end at the recorded pitch, retriggers on a new attack, streams beyond its RAM window |

A list containing keys or loop requires the entire WAV to fit even when one-shot is also selected. PCM16 and PCM24 mono or stereo at 8–96 kHz are mixed down to mono PCM16. A preloaded clip needs 32 bytes plus two bytes per frame. One-shot alone defaults to a 16 KiB window. The separate browser preview uses decoded local PCM and has a 32 MiB limit. For SoundFont, DecentSampler or Circuit packs, the existing sampler renders a single note to a WAV for the card, up to one second or the selected preload budget. Copy the downloaded file to the indicated path. The original bank remains on the computer.

## Loader and playback contract

The loader accepts the Firmware Designer MM2S record for its processor. The editor recompiles the selected C++ modules as a linked group. Per ADR 0029, a USB change stops and replaces the whole group. Sound selection within the loaded group requires no rebuild. USB identity and interfaces remain stable during a swap. The firmware does not write flash through the serial upload path.

* `id` reports `MMHW2`, profile and `idle` or `rack`. The client checks the profile before sending a trusted program. The old MM2 receiver retains its own protocol until replaced.
* `rack` declares the length and requests a stop at a music packet boundary. `ready` waits for the music core. Ordered `data` commands and `commit` use the existing offset and CRC protocol. The shared loader validates the pool, entries and relocation sites before moving the group within the arena. Cancellation, disconnect during upload or timeout restores the startup image or idle state. CRC detects transfer errors. Only load trusted code.
* The first mount describes the USB roles, programs and labels. The optional second mount starts with `MMS1`, a count and up to four entries. Each uses one byte each for KiB, root, streaming flag and UTF-8 path length, followed by the path. The sample table in `Frame.reserved` supplies relative offsets for both ARM and WASM. Core 0 owns read-only FatFs and the R138 SPI driver. Core 1 runs the voice kernels without filesystem calls. A missing or unsuitable file silences that sample. The browser decodes the `media` error mask to report affected files after upload.

## Software evidence and remaining work

The wizard and Firmware Designer generated byte-identical 244,736-byte UF2 files for the reference rack. This fixture has 19 program choices, three simultaneous registers, a separate Kit, APC Key 25 mk2, MPK mini mk3, Circuit Tracks, MicroFreak, generic MIDI, a bridge, Live Steps at 108 BPM, filter, Drive, Echo and Room. The planner places the output 46 µs past the 666.7 µs deadline before adding the five CC mappings. The linked image has 4,152 bytes free at that point. A successful link establishes fit only. Measure worst-case timing and audio dropouts with the intended devices.

Adding five source-specific mappings produced a 248,832-byte UF2. The RP2040 SRAM allocation used 45,056 bytes for modules, 28,672 for buffers, 83,352 for state and 110,592 for services. This leaves 2,664 bytes of the 270,336-byte plan unallocated. The code pool and track history remain configurable. The stock Pico plan from an earlier wizard tab is recognized on import and upgraded to the PiZero defaults. Review the memory tab when importing an older project.

The ARM replay uses simulated USB, storage and queue calls. It exercises the linked image, fresh note reporting, keyboard removal, SD error classification, controller isolation, the bridge and capture without a DAC. The RAM-only file contains only RP2040 SRAM addresses. Browser checks use software serial ports. No physical PiZero recognition, sample playback, USB audio quality or sustained polyphony result is claimed.

The SD replay supplies a FAT16 volume through the sector reader. For all three modules it compares 10,560 mono frames from the ARM program with the actual browser WASM output, checks note end, loop and retrigger, and crosses the streaming ring boundary. Serial replay exercises directory access, invalid offsets, checksum failure and a successful rack replacement. The 175,616-byte one-shot UF2 and the project reopened in Firmware Designer produced identical serial records. The browser also rendered the reference SoundFont and DecentSampler notes. Separate layer tests built the PiZero and both native USB board selections, exercising Solo and Layer in Play A and B.

The remaining bench check is to install on the intended board, check the card, hub and key, browse a real directory, upload a trusted WAV rack, listen to J1 and verify repeated notes and sustained throughput. Verify unplug behaviour, native USB profile enumeration, target-specific timing and simultaneous streams before claiming hardware performance. No physical target was accessed.

### Reproduce

Use the [shared toolchain and local web origins](README.md#architecture-and-replay). Regenerate the browser bundle with `node labs/hardware-design/bundle-stage.mjs` after changing shared transport code. From the repository root run

```sh
lab=labs/hardware-design/ws34641
out=$(mktemp -d)
ram=$(mktemp -d)
usb=$(mktemp -d)
WS_PIZERO=ON MM_NATIVE_ONLY=ON bash "$lab/build.sh" "$usb"
WS_PIZERO=ON bash "$lab/build.sh" "$out"
WS_PIZERO=ON PICO_NO_FLASH=ON bash "$lab/build.sh" "$ram"
cmp "$out/mpk_host.uf2" labs/apc-emulator/web/standard/designer/rp2040-pizero.uf2
cmp "$ram/mpk_host.uf2" configurator/web/hardware-design/rp2040-pizero-check.uf2
python3 "$lab/replay.py" "$ram" "$ram/mpk_host.uf2"
cmp "$usb/mpk_host.uf2" labs/apc-emulator/web/standard/designer/rp2040-usb.uf2
python3 "$lab/loader.py" "$out/mpk_host.uf2" "$out/loader.uf2"
python3 "$lab/loader.py" "$usb/mpk_host.uf2" "$usb/loader.uf2"
cmp "$out/loader.uf2" configurator/web/hardware-design/rp2040-pizero-loader.uf2
cmp "$usb/loader.uf2" configurator/web/hardware-design/rp2040-usb-loader.uf2
node "$lab/check.cjs"
for item in pi2040-1 pico-1 zero-1; do ITEM=$item node "$lab/layers.cjs"; done
for mode in stream keys loop; do
  MODE=$mode node "$lab/samples.cjs" "$out"
  python3 "$lab/replay.py" "$out" "$out/$mode.uf2"
done
PIZERO=1 PIANO_OUT="$out/Three" node "$lab/from-scratch.cjs"
node "$lab/controls.cjs" "$out"
python3 "$lab/replay.py" "$out" "$out/Mapped.uf2" "$out/Mapped.pcm" --mapped
PIZERO=1 node "$lab/browser.cjs" "$out/Mapped.pcm"
node "$lab/install.mjs"
node "$lab/memory.mjs"
node labs/hardware-design/web-midi-browser.cjs
```

Keep the wizard, Board Live, generated bundle, native transport, planner, Firmware Designer and matching RP2040 UF2 templates together. The RP2350-USB-C images are outside this update.
