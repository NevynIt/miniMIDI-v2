# miniMIDI v2

**Play one key. Hear a chord. Rewire the band while it plays.** miniMIDI is a stackable MIDI and audio instrument you can explore in a browser, run on a Raspberry Pi Pico or build from open board designs.

[**▶ Play miniMIDI Studio**](https://nevynit.github.io/miniMIDI-v2/studio/) · [All browser labs](https://nevynit.github.io/miniMIDI-v2/) · [Pico & Pico 2 downloads](https://nevynit.github.io/miniMIDI-v2/#firmware) · [Hardware guide](docs/product-guide/miniMIDI-v2.md) · [KiCad projects](#board-projects)

[![Open Studio to play First Light, Glass Tide, Night Train, Night Ferry, Tide and Afterglow](docs/showcase/sets.png)](https://nevynit.github.io/miniMIDI-v2/studio/)

[Browse the public demo directory](https://nevynit.github.io/miniMIDI-v2/directory.html) · [Circuit Tracks Player](https://nevynit.github.io/miniMIDI-v2/circuit-tracks/) · [Board Finder and setup wizard](https://nevynit.github.io/miniMIDI-v2/configurator/hardware-design/)

In **Studio**, turn your volume down, choose **Enable sound** and press **Simulate Pico**. Afterglow starts playing. Inspect the Lua setup or change the beat while the sequencer runs. Pick another cover to change the set. No install or board required.

## miniMIDI Labs

[Design principles](docs/design-principles.md) guide USB MIDI products, home builds, browser programming and detachable displays.

[**One miniMIDI experience**](docs/one-minimidi.md) describes what should stay the same when you move a performance between a board, browser, Linux Pi and Android. See [how builds are compared](docs/one-minimidi.md#reference-performance).

**Crossing 1.5 Studio** runs in your browser with General MIDI instruments, scene editing and stereo tape. The offline bundle includes the player, guide, source and notices. [Open Studio](https://nevynit.github.io/miniMIDI-v2/crossing-1.5/) · [Download the bundle](https://github.com/NevynIt/miniMIDI-v2/raw/refs/heads/main/docs/showcase/demos/crossing-1.5/Studio-1.5.zip)

Explore the module loader, shared memory and audio timing in the [firmware architecture explorer](https://nevynit.github.io/miniMIDI-v2/firmware-architecture/).

Choose **Enable sound** once to listen across the demos. **Mute sound** silences the other Labs tabs too.

[**Play APC Live**](https://nevynit.github.io/miniMIDI-v2/apc-emulator/live/) with the virtual keys or connect an APC Key 25 mk2. Try [four drum velocities](https://nevynit.github.io/miniMIDI-v2/apc-emulator/live/#pads), [edit a 32-step phrase](https://nevynit.github.io/miniMIDI-v2/apc-emulator/live/#brightness) or [read the controls and board guide](labs/apc-emulator/performance/README.md).

| [▶ Glass Tide](https://nevynit.github.io/miniMIDI-v2/dsp-vm/tide.html) | [▶ Night Train](https://nevynit.github.io/miniMIDI-v2/sequencer/night-train.html) | [▶ Night Ferry](https://nevynit.github.io/miniMIDI-v2/patchbay/artifacts/Night-Ferry.html) |
| --- | --- | --- |
| [![Glass Tide FM controls and keyboard](docs/showcase/glass-tide.jpg)](https://nevynit.github.io/miniMIDI-v2/dsp-vm/tide.html) | [![Night Train eight-track step sequencer](docs/showcase/night-train.jpg)](https://nevynit.github.io/miniMIDI-v2/sequencer/night-train.html) | [![Night Ferry MIDI and audio routing](docs/showcase/night-ferry.jpg)](https://nevynit.github.io/miniMIDI-v2/patchbay/artifacts/Night-Ferry.html) |
| **Play here** → hold A. Switch major to minor and hear one voice move. | **Start show** → tap a step. Four more parts join at bar three. | **Play** → choose Fog bank. Tap Bells → Left to hear the dry bells. |
| [Inside the synth](labs/dsp-vm/docs/glass-tide.md) | [Inside the sequencer](labs/sequencer/docs/interface.md) | [Inside the patchbay](labs/patchbay/README.md) |

The browser runs the C++ engines through WebAssembly. [Step through a DSP instruction](https://nevynit.github.io/miniMIDI-v2/dsp-vm/guide.html), [run a Lua score](https://nevynit.github.io/miniMIDI-v2/lua-runtime/) or [record a single note while hearing a chord](https://nevynit.github.io/miniMIDI-v2/patchbay/). [Midnight Glass](labs/ORCHESTRATION.md#midnight-glass) sketches how those pieces fit together.

[**Explore the DSP demos**](https://nevynit.github.io/miniMIDI-v2/dsp-vm/demos.html) · [Play a synth with drums](https://nevynit.github.io/miniMIDI-v2/dsp-vm/undertow.html) · [Edit a chord as it rings](https://nevynit.github.io/miniMIDI-v2/dsp-vm/live-edits.html) · [Replay a three-board concert trace](https://nevynit.github.io/miniMIDI-v2/afterglow/)

[Open mMedia](https://nevynit.github.io/miniMIDI-v2/mmedia/) to audition sampled instruments. Play the demo, compare two SoundFonts on the same song or [open your own library](labs/mmedia/README.md) without uploading it.

[Listen to Pico USB recordings with CPU traces](https://nevynit.github.io/miniMIDI-v2/studio/Studio.html) or [simulate one probe switching between three boards](https://nevynit.github.io/miniMIDI-v2/probe-hub/). The [bench notebook](labs/probe-hub/docs/quiet-bench-results.md) covers 54,000 UART replies, concurrent flash checks and what failed. Trace a lead on the [four-board R9 panel](https://nevynit.github.io/miniMIDI-v2/probe-hub/wiring-explorer.html), then explore the [earlier wiring map](https://nevynit.github.io/miniMIDI-v2/probe-hub/wiring.html) and [all lab briefs](labs/README.md#experiments).

## Start with two slots

Choose a base, then add processing, stereo audio, TRS MIDI or Eurorack CV and gate. Finish the stack with buttons, an OLED or an 8 × 8 RGB panel.

![KiCad 3D render of the Two-slot Base with Processing and UI in top bay 1 and Audio and LED in top bay 2](docs/product-guide/assets/two-slot-exploded.png)

[**Visual guide (PDF)**](docs/product-guide/miniMIDI-v2.pdf) · [**Read the guide on GitHub**](docs/product-guide/miniMIDI-v2.md) · [**Firmware atlas**](https://nevynit.github.io/miniMIDI-v2/atlas.html#apc-base) · [**Firmware notes**](firmware/README.md)

The illustrated build puts **Processing + UI** in top bay 1 and **Audio + LED** in top bay 2. The Two-slot Base also has two underside bays. It distributes 5 V from a dedicated inlet and provides USB device and host ports and microSD storage.

| Base | Footprint | Top bays | Underside bays | Module positions |
| --- | --- | ---: | ---: | --- |
| **Two-slot Base** | 140 × 50 mm | 2 | 2 | 8 top + 8 bottom |
| **Four-slot Base** | 280 × 50 mm | 4 | 0 | 16 top + 0 bottom |
| **Compact Base** | 69.8 × 50 mm | 1 | 1 | 4 top + 4 bottom |

Each bay supports four mechanical and discovery positions. Loaded power, physical fit, and bus timing require prototype checks for the intended build.

![Two-slot, four-slot and compact base footprints at the same scale](docs/product-guide/assets/base-comparison.png)

## How the stack works

- **Mating.** Each bay has two 14-pin rows. Match the A/B rows and their pin-1 marks. Build outward from the base on either face, rotating the next board 180° at each pass-through step. UI and LED are end modules.
- **Discovery.** The Two-slot and Four-slot bases select bays 1–4 with channels 0–3 of the I²C switch at `0x72`. Compact Base uses a separate bus for each face. Every bay starts at height `000` and uses module switch addresses `0x70`, `0x71`, `0x73`, and `0x77`. Each addressed switch exposes its module EEPROM at `0x50`.
- **Shared signals.** The base distributes stack power and clocks the digital audio bus. Per-bay terminal signals support functions such as RGB data. A Spacer passes signals through and advances the logical height without an I²C device at that position.

![Two-slot I²C discovery tree](docs/product-guide/assets/i2c-tree.svg)

On the Two-slot Base, bays **1 / 2** are top left/right. Looking through the board from above, bays **3 / 4** are underneath at left/right. Viewed directly from below, the bay order reads **4 / 3**. The [bay map](docs/product-guide/miniMIDI-v2.md#locate-the-two-slot-base-bays) labels the A/B connector rows for both faces.

## Board projects

Open the `.kicad_pro` files in **KiCad 10.0.8** with their local libraries and child sheets in place. The [visual guide](docs/product-guide/miniMIDI-v2.md) includes color front, underside, and populated 3D views of all eleven boards.

| Board | Role | KiCad | Schematic | Design notes |
| --- | --- | --- | --- | --- |
| **Two-slot Base** | Dual-face controller and backplane with two bays per face | [Project](hardware/base-two-slot/miniMIDI_Base_A1_2Slot.kicad_pro) | [PDF](docs/product-guide/schematics/base-two-slot.pdf) | [Two-slot layout](hardware/base-two-slot/README.md) |
| **Four-slot Base** | Flat four-bay controller and backplane | [Project](hardware/base/miniMIDI_Base_A1.kicad_pro) | [PDF](docs/product-guide/schematics/base.pdf) | [Routing and interface](hardware/base/README.md) |
| **Compact Base** | Two-face controller and backplane | [Project](hardware/base-dual-face/miniMIDI_Base_DualFace_A0.kicad_pro) | [PDF](docs/product-guide/schematics/base-dual-face.pdf) | [Dual-face stacking](hardware/base-dual-face/README.md) |
| **Processing** | Stackable RP2350A, local USB and storage | [Project](hardware/processing/miniMIDI_Processing_A3.kicad_pro) | [PDF](docs/product-guide/schematics/processing.pdf) | [Routing and assembly](hardware/processing/START_HERE.md) |
| **Wireless Processing** | ESP32-S3 with Wi-Fi, Bluetooth LE, optional microSD, and selectable stack or standalone USB-C power | [Project](hardware/processing-esp32/miniMIDI_Processing_ESP32_A1.kicad_pro) | [PDF](docs/product-guide/schematics/processing-esp32.pdf) | [Routing and assembly](hardware/processing-esp32/START_HERE.md) |
| **Audio** | Stereo codec with through-hole TRS jacks | [Project](hardware/audio/miniMIDI_Audio.kicad_pro) | [PDF](docs/product-guide/schematics/audio.pdf) | [Jack wiring and fit](hardware/audio/README.md) |
| **UI** | Twelve buttons and an I²C OLED header | [Project](hardware/ui/miniMIDI_UI.kicad_pro) | [PDF](docs/product-guide/schematics/ui.pdf) | [Switch and display fit](hardware/ui/README.md) |
| **LED** | 64-pixel RGB terminal with external power option | [Project](hardware/led/miniMIDI_LED.kicad_pro) | [PDF](docs/product-guide/schematics/led.pdf) | [Jumpers and expansion](hardware/led/README.md) |
| **TRS MIDI** | Four Type A TRS MIDI inputs and four outputs | [Project](hardware/trs-midi/miniMIDI_TRS_MIDI_A0.kicad_pro) | [PDF](docs/product-guide/schematics/trs-midi.pdf) | [Port layout and USB service](hardware/trs-midi/README.md) |
| **Eurorack CV and gate** | Two CV and two gate/clock inputs, plus two CV and two gate/clock outputs | [Project](hardware/eurorack-cv/miniMIDI_Eurorack_CV_A0.kicad_pro) | [PDF](docs/product-guide/schematics/eurorack-cv.pdf) | [Patch layout and USB service](hardware/eurorack-cv/README.md) |
| **Spacer** | Passive pass-through, rotation and height step | [Project](hardware/spacer/miniMIDI_Spacer.kicad_pro) | [PDF](docs/product-guide/schematics/spacer.pdf) | [Spacer wiring](hardware/spacer/README.md) |

## MIDI and Eurorack modules

Both modules put four jacks along each long edge of a 69.8 × 50 mm board that fits the Processing stack footprint. The mirrored positions keep signal roles and directions at the same physical locations through a 180° turn. Each board uses an RP2350A with 2 MiB of QSPI flash and no PSRAM.

A six-pin header on the short edge connects to a USB-C breakout for native USB data, UF2 flashing, and 5 V standalone power. [USB service header](hardware/standalone-usb.md)

The routed A0 layouts pass KiCad ERC, DRC, connectivity, and schematic parity. An assembled stack, plug fit, and hardware behavior still need prototype checks. [TRS MIDI verification](hardware/trs-midi/verification/README.md) · [Eurorack verification](hardware/eurorack-cv/verification/README.md)

## Build and verification

The boards are engineering prototypes. The Labs tests use development boards. The assembled stack still needs checks for physical fit, loaded power and bus timing. Use the [hardware files and verification index](docs/hardware-import.md) for Gerbers, BOMs, placement files, and KiCad check reports. The [assembly markings](hardware/ASSEMBLY_MARKINGS.md) explain the printed part codes and orientation marks.

Download or clone the repository to keep the PDF guide's [schematic files](docs/product-guide/schematics) beside it. The Markdown guide and the table above also link directly to the schematic PDFs on GitHub.

For software builds, see the [lab index](labs/README.md), [shared development container](labs/environment/README.md) and [browser gallery build](docs/showcase/README.md).

## License

[MIT](LICENSE)
