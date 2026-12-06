# Base A1 2-Slot

Open [the KiCad project](miniMIDI_Base_A1_2Slot.kicad_pro). This 140 × 50 mm four-layer Base keeps slots 1 and 2, their original mounting and connector coordinates, and their 0°/180° orientations. The PCB area is 7,000 mm², half that of the [four-slot Base A1](../base/README.md).

The controller, USB device/host and power circuits, storage, and the two retained slot interfaces carry over from Base A1. I²C discovery uses channels 0 and 1 at the existing root address of 0x72. The unused mux channels and the four unused terminal GPIOs are marked no-connect. The slot 2 power branch is tied into the existing power trunk, and the PCB has a finished routed edge at x = 140 mm.

## Quote files

- [Gerber and drill ZIP](fabrication/Base_A1_2Slot_Gerbers.zip)
- [BOM](bom.csv) and [placement coordinates](placement.csv)
- [Stack pinout](interface/connector_pinout.csv), [header locations](interface/header_coordinates.csv), and [GPIO map](interface/base_gpio_map.csv)

Quote the PCB as one intact 140 × 50 mm board, using the original 1.6 mm four-layer 7628 FR-4 stack and 0.30 mm minimum plated drill. The BOM and placement CSV are engineering references for preparing an assembly quote.

KiCad 10.0.8 reported zero [ERC findings](verification/ERC.json), [DRC violations, unrouted connections, and schematic-to-PCB mismatches](verification/DRC.json) after zone refill. Physical fit, power delivery under load, and TDM and I²C operation remain prototype bench checks.
