# Audio A1 PJ-3200

This four-layer Audio A1 board uses four PJ-3200 through-hole jacks. J2 and J3 are stereo inputs. J4 and J5 are line outputs. The 69.8 × 50 mm outline fits the common miniMIDI module bays.

The footprint uses three 0.70 × 1.30 mm plated slots and two Ø1.20 mm unplated locating holes per jack. The PCB maps terminal 4 to tip, terminal 2 to ring, and terminal 3 to sleeve. The 3D model shows the approximate body and plug opening. [XKB PJ-3200 drawing](https://xonstorage.z8.web.core.windows.net/pdf/xkb_pj3200_apr22_xonlink.pdf)

Before ordering the batch, check the terminal map with a TRS plug and a continuity meter on one of the actual jacks. Check the locating peg and solder tail dimensions against the footprint and verify tail clearance to the next board in the stack. For SMT assembly, leave J2–J5 for hand soldering. Ten boards take 40 jacks before spares.

[KiCad project](miniMIDI_Audio_A1_PJ3200.kicad_pro) · [Gerbers and drill files](fabrication/Audio_A1_PJ3200_Gerbers.zip) · [BOM](bom.csv) · [Placement](placement.csv) · [ERC](verification/ERC.json) · [DRC and schematic parity](verification/DRC.json)
