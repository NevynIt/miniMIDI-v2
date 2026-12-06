# Hardware files and verification

The [board index](../README.md#board-projects) covers the eight active KiCad projects under `hardware/`. Use the editable project and its local libraries together in KiCad 10.0.8. For stack layouts, board views, and the exported schematics, see the [visual guide](product-guide/miniMIDI-v2.md).

## Fabrication and assembly

The Gerber and drill ZIPs are prototype references. The current editable layouts include [assembly markings](../hardware/ASSEMBLY_MARKINGS.md) added after the ZIPs were exported. Regenerate plots from the editable board when the current silkscreen is needed. Compact Base A0 remains an engineering design with an editable project.

The standard minimum plated drill is 0.30 mm. Keep the four-slot Base A1 outline intact at 280 × 50 mm for fabrication. Its 140 and 210 mm markings are guides for separately validated user cuts. The two-slot variant has its own finished 140 × 50 mm outline. Compact Base A0 and all five modules have 69.8 × 50 mm outlines. The 70 mm bay pitch gives adjacent modules a nominal 0.2 mm PCB-edge gap.

| Board | Gerbers and drills | Assembly and interfaces |
| --- | --- | --- |
| Base A1 2-Slot | [ZIP](../hardware/base-two-slot/fabrication/Base_A1_2Slot_Gerbers.zip) | [BOM](../hardware/base-two-slot/bom.csv), [placement](../hardware/base-two-slot/placement.csv) |
| Base A1 4-Slot | [ZIP](../hardware/base/fabrication/Base_A1_Gerbers.zip) | [BOM](../hardware/base/bom.csv), [placement](../hardware/base/placement.csv) |
| Compact Base A0 | Engineering design | [Design notes](../hardware/base-dual-face/README.md), [connector pinout](../hardware/base-dual-face/interface/connector_pinout.csv) |
| Processing A3 | [ZIP](../hardware/processing/fabrication/Processing_A3_Gerbers.zip) | [Top BOM](../hardware/processing/assembly/JLCPCB-top-BOM.csv), [top placement](../hardware/processing/assembly/JLCPCB-top-CPL.csv) |
| Audio A1 PJ-3200 | [ZIP](../hardware/audio-pj3200/fabrication/Audio_A1_PJ3200_Gerbers.zip) | [BOM](../hardware/audio-pj3200/bom.csv), [placement](../hardware/audio-pj3200/placement.csv) |
| UI A1 TWTADE | [ZIP](../hardware/ui-twtade/fabrication/UI_A1_TWTADE_Gerbers.zip) | [BOM](../hardware/ui-twtade/bom.csv), [placement](../hardware/ui-twtade/placement.csv) |
| LED A1 | [ZIP](../hardware/led/fabrication/LED_A1_Gerbers.zip) | [BOM](../hardware/led/bom.csv), [placement](../hardware/led/placement.csv) |
| Spacer A2 | [ZIP](../hardware/spacer/Fabrication/Spacer_A2_Gerbers.zip) | [Connector pinout](../hardware/spacer/connector_pinout.csv) |

## KiCad checks

These are saved CAD check reports. Use the board notes for report context and bench checks, including fit, inrush, bus timing, and loaded voltage. Processing A3's saved ERC reports retain off-grid warnings and an intentional isolated height label.

| Board | PCB report | Schematic report |
| --- | --- | --- |
| Base A1 2-Slot | [DRC](../hardware/base-two-slot/verification/DRC.json) | [ERC](../hardware/base-two-slot/verification/ERC.json) |
| Base A1 4-Slot | [DRC](../hardware/base/release-checks/DRC.json) | [ERC](../hardware/base/release-checks/ERC.json) |
| Compact Base A0 | [DRC](../hardware/base-dual-face/verification/DRC.json) | [ERC](../hardware/base-dual-face/verification/ERC.json) |
| Processing A3 | [DRC](../hardware/processing/release-checks/DRC.json) | [ERC](../hardware/processing/release-checks/ERC.json) |
| Audio A1 PJ-3200 | [DRC](../hardware/audio-pj3200/verification/DRC.json) | [ERC](../hardware/audio-pj3200/verification/ERC.json) |
| UI A1 TWTADE | [DRC](../hardware/ui-twtade/verification/DRC.json) | [ERC](../hardware/ui-twtade/verification/ERC.json) |
| LED A1 | [DRC](../hardware/led/release-checks/DRC.json) | [ERC](../hardware/led/release-checks/ERC.json) |
| Spacer A2 | [DRC](../hardware/spacer/release-checks/DRC.json) | [ERC](../hardware/spacer/release-checks/ERC.json) |

## 3D assembly views

Open **View → 3D Viewer** in the PCB Editor. Install the standard KiCad 10 3D model library for common packages, and keep the [shared STEP envelopes](../hardware/3dmodels) and the [PJ-3200 model](../hardware/audio-pj3200/3dmodels/PJ-3200-envelope.step) in their project-relative locations.

The renders use generic models for some headers and simplified envelopes for parts such as USB-C and microSD connectors, the RP2350A, the PJ-3200 jacks, and the RGB pixels. The OLED is a separately mounted module. Check mating heights, connector bodies, and display clearance using the actual parts.
