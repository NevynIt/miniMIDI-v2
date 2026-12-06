# Compact Base A0

Open the [KiCad project](miniMIDI_Base_DualFace_A0.kicad_pro). This engineering design puts the RP2350A and one USB-C device and power port on a 69.8 × 50 mm four-layer PCB. One pair of female sockets is mounted on each face. Each face addresses up to four logical modules.

## Stacking

The top face takes a standard module. The bottom face takes that same module turned over left-to-right, so its component face points away from the Base. The lower A socket is at x = 65 mm and the lower B socket is at x = 8 mm. Both sides preserve pin order and the physical pin-1 y coordinate of 8.49 mm. The three millimetre stagger separates the opposing socket rows. Use hardware supports for tall stacks and check connector body and solder-tail height with real parts.

| Face | Discovery controller | First slot ID | Terminal data | Heights on that bus |
| --- | --- | --- | --- | --- |
| Top | I²C0 on GP4 and GP5 | 0 | GP2 and GP3 | 000, 001, 011, 111 |
| Bottom | I²C1 on GP10 and GP11 | 1 | GP6 and GP7 | 000, 001, 011, 111 |

Firmware identifies modules by **bus and address**. Both buses start at 0x70 and then scan 0x71, 0x73 and 0x77. Start at 100 kHz and continue past empty heights. A Spacer consumes one height. UI and LED are end modules because they have no outgoing sockets. Four positions on a face therefore require pass-through modules or spacers before any terminal board.

The two faces share 5 V, reset and IRQ, and the TDM clock and data bus. GP15 drives the shared discovery mux reset. TDM data lanes D0 through D3 use contiguous GP24 through GP27. Assign TDM slots across both faces and verify the loaded timing and return-driver behavior before mixing audio or processing modules on a full stack. Separate discovery does not create two audio buses.

## Single USB-C power input

The device receptacle supplies the local controller through F1 and U90. U5 switches 5 V to both faces. R300 holds the switch off during boot. GP28 and GP29 sense the two CC pins on ADC2 and ADC3 through high-impedance dividers with filter capacitors. GP14 enables stack power after the firmware has qualified the source. Validate the CC detection thresholds, input inrush, and actual load-switch timing before enabling a stack on a USB host.

Four logical modules per face is a discovery and connector capacity. The current budget is shared by the Base and both faces, subject to the source advertisement and the inherited U90 limiter setting. Measure startup and worst-case loads, including RGB at full brightness, before qualifying a module combination. The LED board can use its own LED supply if the stack budget is insufficient.

- [Connector pinout and coordinates](interface/connector_pinout.csv)
- [RP2350 GPIO map](interface/gpio_map.csv)
- [Expected discovery addresses](interface/discovery_addresses.csv)
- [Supplied board design rules](drc.md)

## Routing and verification

The PCB uses the standard 1.6 mm four-layer 7628 stack with 35 µm outer copper, 15.2 µm inner copper and 0.2104 mm prepreg. In1.Cu provides the main ground reference, and In2.Cu carries the 3.3 V pour. All SMD footprints are on the top face, and all vias use conventional 0.65 mm lands with 0.30 mm drills. The routed outline is 69.8 × 50 mm. The four stack sockets keep their original face and pin coordinates. [Standard stack reference](../base/validation/STANDARD_ROUTING.md)

KiCad 10.0.8 reports zero PCB DRC errors, warnings, open connections and schematic-to-PCB mismatches. The schematic passes ERC with zero findings.

The layout carries over 83 native USB track and via objects from Base A1 2-Slot. Ground coverage matches at all 5,628 points sampled under the USB routes. The main coupled section uses 0.24 mm tracks and a 0.16 mm edge gap, which models at about 95 Ω on the standard stack. D+/D− path skew is below 0.01 mm for each USB-C orientation.

The QSPI clock, data and chip-select routes retain their original copper. The processor-to-memory paths measure approximately 14.2–29.8 mm. The comparison records local changes in the surrounding ground fill. TDM paths to the two faces measure approximately 32.8–95.1 mm from the RP2350 pads, excluding the gap across series resistor bodies. Prototype verification still covers USB in both orientations, QSPI timing and TDM with the intended stacks connected.

- [Electrical rules check](verification/ERC.json)
- [PCB rules and connectivity](verification/DRC.json)
- [Opposing socket geometry](verification/socket-geometry.json)
- [USB geometry and reference-plane comparison](verification/usb-comparison.json)
- [QSPI geometry and reference-plane comparison](verification/qspi-comparison.json)
- [USB, QSPI and TDM path measurements](verification/signal-paths.json)
