# Hardware files and verification

The [board index](../README.md#board-projects) covers the KiCad projects under `hardware/`. Use the editable project and its local libraries together in KiCad 10.0.8. For stack layouts, board views, and the exported schematics, see the [visual guide](product-guide/miniMIDI-v2.md).

## Fabrication and assembly

The Gerber and drill ZIPs are prototype references. The A2 Two-slot Base ZIP covers the dual-face layout and both silkscreen faces. Compare other archived exports with the current editable layouts for [assembly markings](../hardware/ASSEMBLY_MARKINGS.md). Compact Base remains an engineering design with an editable project.

The standard minimum plated drill is 0.30 mm. Keep the Four-slot Base outline intact at 280 × 50 mm for fabrication. Its 140 and 210 mm markings are guides for separately validated user cuts. The Two-slot Base has a finished 140 × 50 mm outline and two bays per face. Compact Base and the stack modules have 69.8 × 50 mm outlines. The 70 mm bay pitch gives adjacent modules a nominal 0.2 mm PCB-edge gap.

| Board | Gerbers and drills | Assembly and interfaces |
| --- | --- | --- |
| Two-slot Base | [A2 dual-face ZIP](../hardware/base-two-slot/fabrication/Base_A2_2Slot_Gerbers.zip) | [BOM](../hardware/base-two-slot/bom.csv), [placement](../hardware/base-two-slot/placement.csv), [bay layout](../hardware/base-two-slot/README.md#bay-layout-and-discovery) |
| Four-slot Base | [ZIP](../hardware/base/fabrication/Base_A1_Gerbers.zip) | [BOM](../hardware/base/bom.csv), [placement](../hardware/base/placement.csv) |
| Compact Base | Engineering design | [Design notes](../hardware/base-dual-face/README.md), [connector pinout](../hardware/base-dual-face/interface/connector_pinout.csv) |
| Processing | [ZIP](../hardware/processing/fabrication/Processing_A3_Gerbers.zip) | [Top BOM](../hardware/processing/assembly/JLCPCB-top-BOM.csv), [top placement](../hardware/processing/assembly/JLCPCB-top-CPL.csv) |
| Wireless Processing | [ZIP](../hardware/processing-esp32/fabrication/Processing_ESP32_A1_Gerbers.zip) | [BOM](../hardware/processing-esp32/assembly/BOM.csv), [top placement](../hardware/processing-esp32/assembly/top-placement.csv) |
| Audio | [ZIP](../hardware/audio/fabrication/Audio_Gerbers.zip) | [BOM](../hardware/audio/bom.csv), [placement](../hardware/audio/placement.csv) |
| UI | [ZIP](../hardware/ui/fabrication/UI_Gerbers.zip) | [BOM](../hardware/ui/bom.csv), [placement](../hardware/ui/placement.csv) |
| LED | [ZIP](../hardware/led/fabrication/LED_Gerbers.zip) | [BOM](../hardware/led/bom.csv), [placement](../hardware/led/placement.csv) |
| Spacer | [ZIP](../hardware/spacer/Fabrication/Spacer_Gerbers.zip) | [Connector pinout](../hardware/spacer/connector_pinout.csv) |

## KiCad checks

These are saved CAD check reports. Use the board notes for report context and bench checks, including fit, inrush, bus timing, and loaded voltage. Processing's saved ERC reports retain off-grid warnings and an intentional isolated height label.

| Board | PCB report | Schematic report |
| --- | --- | --- |
| Two-slot Base | [DRC](../hardware/base-two-slot/verification/DRC.json) | [ERC](../hardware/base-two-slot/verification/ERC.json) |
| Four-slot Base | [DRC](../hardware/base/release-checks/DRC.json) | [ERC](../hardware/base/release-checks/ERC.json) |
| Compact Base | [DRC](../hardware/base-dual-face/verification/DRC.json) | [ERC](../hardware/base-dual-face/verification/ERC.json) |
| Processing | [DRC](../hardware/processing/release-checks/DRC.json) | [ERC](../hardware/processing/release-checks/ERC.json) |
| Wireless Processing | [DRC](../hardware/processing-esp32/verification/DRC.json) | [ERC](../hardware/processing-esp32/verification/ERC.json) |
| Audio | [DRC](../hardware/audio/verification/DRC.json) | [ERC](../hardware/audio/verification/ERC.json) |
| UI | [DRC](../hardware/ui/verification/DRC.json) | [ERC](../hardware/ui/verification/ERC.json) |
| LED | [DRC](../hardware/led/release-checks/DRC.json) | [ERC](../hardware/led/release-checks/ERC.json) |
| Spacer | [DRC](../hardware/spacer/release-checks/DRC.json) | [ERC](../hardware/spacer/release-checks/ERC.json) |

## 3D assembly views

Open **View → 3D Viewer** in the PCB Editor. Install the standard KiCad 10 3D model library for common packages, and keep the [shared STEP envelopes](../hardware/3dmodels) and the [PJ-3200 model](../hardware/audio/3dmodels/PJ-3200-envelope.step) in their project-relative locations.

The renders use generic models for some headers and simplified envelopes for parts such as USB-C and microSD connectors, the RP2350A, the PJ-3200 jacks, and the RGB pixels. The OLED is a separately mounted module. Check mating heights, connector bodies, and display clearance using the actual parts.
