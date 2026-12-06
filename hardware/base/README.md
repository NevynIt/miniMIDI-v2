# miniMIDI Base A1 standard-stack revision

Open **miniMIDI_Base_A1.kicad_pro** in KiCad 10.0.8. The active project includes the root schematic, two child sheets, four-layer board, local symbol and footprint libraries, and validation outputs.

KiCad 10.0.8 reports **0 schematic ERC violations**, **0 PCB DRC violations**, **0 schematic-to-board mismatches**, and **0 unconnected items**. Complete the prototype release checks below before fabrication. The board uses the 0.16 mm clearance minimum from the handoff where the layout requires it.

## Standard stack and routing

The board uses stock 1.6 mm four-layer 7628 FR-4. The balanced USB trunks, QSPI fanout and TDM routes were checked after updating every via to a conventional 0.65 mm diameter and 0.30 mm drill. The original board outline, header positions and both front-side 50 × 50 mm assembly zones were verified. See the [stackup, routing and verification notes](validation/STANDARD_ROUTING.md) and the [supplied fabrication rules](drc.md).

## Earlier changes from the handoff

- Reconciled pad rotations with the local footprint library. Fixed the inherited copper overlaps and synchronized PCB pin nets, intentional no-connects and test-point BOM attributes with the schematic.
- Added explicit power-source markers for the regulator, filtered analog rail, ground and fused input. The open slot-ID straps retain the module-side pull-up behavior.
- Used the GCT land pattern for the microSD shield geometry and maintained the USB-C contact ordering. The eight 1×14 stack sockets, sixteen mounting holes, and two DNP probe headers keep the original mechanical locations.
- Moved the USB series resistors, ESD devices, decoupling and regulator components. Selected the polarity-marked Abracon AOTA-B201610S3R3-101-T as L1 and matched pad 1 to the output side, as in the Raspberry Pi example. Used 0603 lands for C1 and C3 to fit the local loops.
- Added top-layer USB paths, local crossovers for the reversible contacts, the crystal path, regulator loops, power trunks and reference-plane copper. The prior candidate used JLC04161H-3313.

- Routed the controller, SD and backplane branches, and added connections between split 3.3 V copper regions. Short signal sections use In1.Cu around the controller fan-out and inside the designated cut windows. The board remains four layers with solid adjacent reference copper beneath the USB traces.
- Routed both slot 1 selector nets through updated U1 escape vias. Rejoined the adjacent memory and I²C branches and bridged the 3.3 V copper sections. Kept the A1 footprint placements and four-layer stack.

## Release checks

| Area | Release evidence needed |
|---|---|
| Electrical and mechanical | Verify all candidate library packages and part numbers against supplier drawings, including the pilot connector stack height and tails, actual USB shell clearance, microSD insertion, and screw and enclosure fit. |
| Input power | Use a known dedicated 5 V USB-C supply rated for 3 A during prototype testing. Passive Rd does not sense the source’s advertised current. Measure F1 and U5 inrush, U90 short behavior and temperature, host and far-slot VBUS droop, and NCP1117 stability and heat. The TPS2553 datasheet gives 1.20–1.375 A at 20 kΩ over its stated test range, with a 1.295 A typical threshold. Retain margin for tolerance, temperature, inrush and peak load. TPS25821 with CHG low advertises USB default current. Its switch limit is higher than the USB 2.0 default-current budget. |
| RP2350 | Compare C1 and C3 effective capacitance with DC bias and temperature. Verify the 1.1 V rail on startup, at sleep/wake and under a load step. Review stencil and exposed-pad via treatment with the assembler. Verify SWD, reset, BOOTSEL, flash and PSRAM at the intended clocks, and microSD at full SPI rate. |
| USB | Confirm the production stackup and compare the actual USB geometry with the 90 Ω differential target. Test both plug orientations, enumeration, host attach, power sequencing and GP13 VBUS detection on powered and unpowered boards. Check native and PIO USB with the target firmware. |
| Discovery and audio | Measure root and stack I²C rise times at 100 kHz and under worst-case loading, check IRQ/reset and powered-off leakage, and measure BCLK, FS and data settling at each slot. Exercise the intended two- to four-slot and stacked configurations. |
| Detachable slots | Treat x=140 and x=210 as user-cut guides. Use a sacrificial board to validate the unpowered cut, slot 4 first, then slot 3 as needed. Verify retained rails, resistance between exposed conductors and insulation after trimming and deburring. The cut geometry requires mechanical review before fabrication. |

See the saved [ERC](release-checks/ERC.json) and [DRC](release-checks/DRC.json) reports and the [current schematic PDF](../../docs/product-guide/schematics/base.pdf).
