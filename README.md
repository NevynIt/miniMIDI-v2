# miniMIDI v2

miniMIDI v2 is a stackable hardware platform for experimenting with MIDI-controlled instruments and audio processors. Choose a base, add RP2350A or ESP32-S3 processing and stereo audio I/O, then finish the stack with buttons, an OLED, or an 8 × 8 RGB panel.

![KiCad 3D render of the exploded Two-slot Base assembly, with Processing and UI on the left and Audio and LED on the right](docs/product-guide/assets/two-slot-exploded.png)

[**Visual guide (PDF)**](docs/product-guide/miniMIDI-v2.pdf) · [**Read the guide on GitHub**](docs/product-guide/miniMIDI-v2.md) · [**Board projects**](#board-projects) · [**Firmware notes**](firmware/README.md)

## Start with two slots

The illustrated build puts **Processing + UI** in bay 1 and **Audio + LED** in bay 2. The base distributes 5 V from a dedicated inlet and provides USB device and host ports and microSD storage. The upper boards provide controls and visual feedback while the lower boards handle processing and analog audio.

| Base | Footprint | How modules fit |
| --- | --- | --- |
| **Two-slot Base** | 140 × 50 mm | Two side-by-side stacks. A compact flat layout for the example build. |
| **Four-slot Base** | 280 × 50 mm | Four side-by-side stacks for a wider layout. |
| **Compact Base** | 69.8 × 50 mm | One stack per face with independent I²C discovery buses and a single USB-C device and power port. |

![Two-slot, four-slot and compact base footprints at the same scale](docs/product-guide/assets/base-comparison.png)

## How the stack works

- **Mating.** Each bay has two 14-pin rows. Match the A/B rows and their pin-1 marks. Rotate the next board 180° above a pass-through board. UI and LED are end modules.
- **Discovery.** Flat bases select a bay through the I²C switch at `0x72`. Compact Base uses a separate bus for each face. On each branch, height straps set module switch addresses `0x70`, `0x71`, `0x73`, and `0x77`. Each addressed switch exposes its module EEPROM at `0x50`.
- **Shared signals.** The base distributes stack power and clocks the digital audio bus. Per-bay terminal signals support functions such as RGB data. A Spacer passes signals through and advances the logical height without an I²C device at that position.

![Two-slot I²C discovery tree](docs/product-guide/assets/i2c-tree.svg)

## Board projects

Open the `.kicad_pro` files in **KiCad 10.0.8** with their local libraries and child sheets in place. The [visual guide](docs/product-guide/miniMIDI-v2.md) includes color front, underside, and populated 3D views of all nine boards.

| Board | Role | KiCad | Schematic | Design notes |
| --- | --- | --- | --- | --- |
| **Two-slot Base** | Flat two-bay controller and backplane | [Project](hardware/base-two-slot/miniMIDI_Base_A1_2Slot.kicad_pro) | [PDF](docs/product-guide/schematics/base-two-slot.pdf) | [Two-slot layout](hardware/base-two-slot/README.md) |
| **Four-slot Base** | Flat four-bay controller and backplane | [Project](hardware/base/miniMIDI_Base_A1.kicad_pro) | [PDF](docs/product-guide/schematics/base.pdf) | [Routing and interface](hardware/base/README.md) |
| **Compact Base** | Two-face controller and backplane | [Project](hardware/base-dual-face/miniMIDI_Base_DualFace_A0.kicad_pro) | [PDF](docs/product-guide/schematics/base-dual-face.pdf) | [Dual-face stacking](hardware/base-dual-face/README.md) |
| **Processing** | Stackable RP2350A, local USB and storage | [Project](hardware/processing/miniMIDI_Processing_A3.kicad_pro) | [PDF](docs/product-guide/schematics/processing.pdf) | [Routing and assembly](hardware/processing/START_HERE.md) |
| **Wireless Processing** | ESP32-S3 with Wi-Fi, Bluetooth LE, optional microSD, and selectable stack or standalone USB-C power | [Project](hardware/processing-esp32/miniMIDI_Processing_ESP32_A1.kicad_pro) | [PDF](docs/product-guide/schematics/processing-esp32.pdf) | [Routing and assembly](hardware/processing-esp32/START_HERE.md) |
| **Audio** | Stereo codec with through-hole TRS jacks | [Project](hardware/audio/miniMIDI_Audio.kicad_pro) | [PDF](docs/product-guide/schematics/audio.pdf) | [Jack wiring and fit](hardware/audio/README.md) |
| **UI** | Twelve buttons and an I²C OLED header | [Project](hardware/ui/miniMIDI_UI.kicad_pro) | [PDF](docs/product-guide/schematics/ui.pdf) | [Switch and display fit](hardware/ui/README.md) |
| **LED** | 64-pixel RGB terminal with external power option | [Project](hardware/led/miniMIDI_LED.kicad_pro) | [PDF](docs/product-guide/schematics/led.pdf) | [Jumpers and expansion](hardware/led/README.md) |
| **Spacer** | Passive pass-through, rotation and height step | [Project](hardware/spacer/miniMIDI_Spacer.kicad_pro) | [PDF](docs/product-guide/schematics/spacer.pdf) | [Spacer wiring](hardware/spacer/README.md) |

## Build and verification

The boards are engineering prototypes. Firmware development and bench checks for fit, loaded power, and bus timing are pending. Use the [hardware files and verification index](docs/hardware-import.md) for Gerbers, BOMs, placement files, and KiCad check reports. The [assembly markings](hardware/ASSEMBLY_MARKINGS.md) explain the printed part codes and orientation marks.

Download or clone the repository to keep the PDF guide's [schematic files](docs/product-guide/schematics) beside it. The Markdown guide and the table above also link directly to the schematic PDFs on GitHub.

## License

[MIT](LICENSE)
