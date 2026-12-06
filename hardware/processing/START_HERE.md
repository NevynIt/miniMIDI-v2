# miniMIDI Processing A3 · Standard four-layer revision

Open `miniMIDI_Processing_A3.kicad_pro` in KiCad 10. The PCB is fully routed. KiCad 10.0.8 reported **zero PCB DRC violations, zero opens, zero schematic-to-PCB parity differences, and zero schematic ERC errors** after the zones were refilled. [PCB DRC report](release-checks/DRC.json) · [Schematic ERC report](release-checks/ERC.json) · [Supplied design rules](verification/PCB_DESIGN_RULES.md)

The 69.8 × 50 mm outline leaves a 0.1 mm inset at each side of the nominal slot. The nine through-hole header footprints and four mounting holes retain their previous locations, layers, orientations, and pad maps. The SMD bodies and lands are on top within x = 10–60 mm and y = 0–50 mm. The two USB-C socket courtyards extend 0.125 mm past the mating edge for clearance. All 240 vias are conventionally plated through holes at 0.65 mm diameter with 0.30 mm drill. The smallest measured component hole wall spacing is 1.54 mm. [Placement audit](verification/smd-placement.csv) · [Original mechanical audit](verification/mechanical-check.txt)

C2 now sits on top near R1. The RP2350 AVDD pin to C2 route is 6.56 mm on the top copper. C2 has a dedicated ground via next to its ground pad. Q2 and R34 moved within the center area and their affected connections were rerouted.

## USB data pairs

The board uses the published JLCPCB default four-layer, 1.6 mm FR-4 stack and nominal 0.2104 mm outer dielectrics. The board design uses 0.16 mm minimum copper clearance and 0.15 mm minimum trace width with 0.20 mm preferred for general routing. [JLCPCB stackup table](https://jlcpcb.com/impedance)

| Nominal coupled section | Width | Gap | Estimated differential impedance |
|---|---:|---:|---:|
| Main top pairs over In1.Cu | 0.218 mm | 0.162 mm | 92–96 Ω |
| Short top PIO pair over In1.Cu | 0.236 mm | 0.164 mm | 91–93 Ω |
| Inner pair cores on In2.Cu over B.Cu | 0.200 mm | 0.180 mm | 88–91 Ω |

The model estimates uniform cross-sections over the stated layers. The ranges reflect mesh and same-layer reference variation. Connectors, vias, fine-pitch fanouts and fabrication tolerances affect the finished board. Measuring the prototype is needed to verify the differential impedance. [Model results](verification/usb-impedance-estimates.txt)

The native PHY resistor-to-mux route has 0.070 mm planar skew. The PIO resistor-to-mux route has 0.002 mm skew. The inter-mux native route has 1.122 mm skew. The two long inner routes use two transitions per lane. The shorter USB paths are on top. The refilled GND polygons cover the USB trace centerlines outside the USB via antipads. Type-C land fanout gives 1.48–2.37 mm planar skew, depending on connector and plug orientation. [Pad-to-pad measurements](verification/usb-paths.csv) · [Reference copper audit](verification/usb-reference.csv)

## QSPI and TDM

QSPI clock and D2 were rerouted. The QSPI clock now runs 17.19 mm on top copper, up from 7.71 mm, and crosses about 1.83 mm of gaps in the projected near reference outside the transition regions, down from about 5.01 mm. The TDM frame sync, D0, D2, and D3 MCU-side routes were rerouted. Frame sync dropped from 152.62 mm to 70.32 mm total copper and from three vias to one. The D0 MCU-side route dropped from 47.82 mm to 29.09 mm. The D2 MCU-side route uses top copper throughout.

The fast-signal audit also records the remaining near-reference transitions and interruptions, including on BCLK and frame sync. BCLK retains its prior routing. The audit measures copper and projected reference coverage. QSPI timing and TDM operation are first-article tests. [Before routing audit](verification/fast-signal-routing-before.txt) · [Final routing audit](verification/fast-signal-routing.txt)

## Assembly files

Use the [standard-stack Gerber and drill ZIP](fabrication/Processing_A3_Gerbers.zip) for this PCB revision. The top-side quote CSVs include C2 and retain the prior component selections. The loose through-hole headers and J6 are outside the quote. The previous JLCPCB sourcing check showed J6 out of public stock. Fit the exact GCT MEM2085-00-115-00-A separately or source it into the assembly order. Verify L1's dot is oriented toward pad 2 (+1V1) and confirm connector orientation in the placement preview. [JLCPCB J6 listing](https://jlcpcb.com/partdetail/C7301405)
