# Two-slot Base

Open [the KiCad project](miniMIDI_Base_A1_2Slot.kicad_pro). The A2 dual-face layout has two bays on each face of a 140 × 50 mm four-layer board. It provides USB device and host ports, a dedicated 5 V inlet, and a microSD slot.

## Bay layout and discovery

| Bay | Face | Position viewed from above | A socket | B socket | Root mux channel |
| --- | --- | --- | --- | --- | ---: |
| 1 | Top | Left | J100 | J101 | 0 |
| 2 | Top | Right | J102 | J103 | 1 |
| 3 | Underside | Left, through the board | J104 | J105 | 2 |
| 4 | Underside | Right, through the board | J106 | J107 | 3 |

Looking directly at the underside, bays **4 / 3** read left to right. Match A to A and B to B using the pin-1 and bay markings on the mating face. The first underside module faces outward, with its components pointing down.

The root I²C mux at `0x72` selects one of the four branches. Each bay starts at height `000` independently and supports four logical heights. The base has **8 top + 8 bottom** mechanical and discovery positions. All bays share the 5 V supply and TDM backplane. Hardware support, loaded power and bus timing require prototype checks.

## Quote files

- [A2 Gerber and drill ZIP](fabrication/Base_A2_2Slot_Gerbers.zip)
- [BOM](bom.csv) and [placement coordinates](placement.csv)
- [Stack pinout](interface/connector_pinout.csv), [header locations](interface/header_coordinates.csv), and [GPIO map](interface/base_gpio_map.csv)

Quote the PCB as one intact 140 × 50 mm board using the 1.6 mm four-layer 7628 FR-4 stack and 0.30 mm minimum plated drill. Use the BOM and placement CSV for the assembly quote, including the sockets on both faces.

See the saved KiCad 10.0.8 [ERC report](verification/ERC.json), [DRC and schematic parity report](verification/DRC.json), and [routing audit](verification/ROUTING.json). Physical fit, power delivery under load, and TDM and I²C operation remain prototype bench checks.
