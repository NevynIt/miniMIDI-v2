# miniMIDI Spacer A2 · two-layer version

Open `miniMIDI_Spacer_A2.kicad_pro` in KiCad 10.0.8 or later. This standalone 69.8 × 50 mm spacer uses standard 1.6 mm two-layer FR-4 and 0.30 mm minimum via drills. The four stacking connectors, mounting holes and external interface retain the A2 geometry. Signals use both copper sides, with ground fills on both sides and a wide bottom-side 5 V trace.

The spacer rotates the next board 180° and consumes one logical height. Lower B10 goes to upper B11, lower B11 goes to upper B12, and upper B10 is open for the next board's pull-up. Lower B12 is unused. Power and all other signals pass through. The spacer has no I²C device. The Base firmware needs to scan past the empty address. See `connector_pinout.csv`.

Order the Gerbers as an individual two-layer board. There are no panel scores or special impedance requirements. Mechanical fit and loaded TDM, I²C and 5 V still need a prototype check. KiCad 10.0.8 reported zero ERC findings, DRC findings, unrouted connections or schematic-to-PCB mismatches.
