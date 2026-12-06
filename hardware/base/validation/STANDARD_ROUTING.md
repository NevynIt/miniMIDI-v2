# Standard-stack routing revision

The 280 × 50 mm base retains four copper layers and the existing footprint placements, including the USB, stack, debug and mechanical interfaces. All 100 SMD footprints are on F.Cu. Their solder lands fit inside the two assembly zones, x=10–60 mm and x=80–130 mm, each spanning y=0–50 mm.

The stack is JLCPCB’s stock 1.6 mm four-layer **No requirement** FR-4 construction, with nominal 35 µm outer copper, 15.2 µm inner copper, 0.2104 mm 7628 prepreg on each side and a 1.065 mm core. In1.Cu provides the main ground reference, and In2.Cu carries the core supply plane and local TDM return copper in the removable slots. [Published stackup](https://jlcpcb.com/impedance)

## Differential USB

Both ports use parallel F.Cu paths over continuous In1.Cu ground. The matching wider sections have 0.24 mm traces and a 0.16 mm edge gap, with the same width changes along D+ and D−. The portions that fan out at the QFN, series resistors, TVS and connector have narrower tracks or wider spacing where the physical clearances require it. Short B.Cu crossovers connect the contacts for the reversed plug orientation.

| Direct top-side route | D+ copper | D− copper | D+/D− skew | 0.24 mm section per polarity |
|---|---:|---:|---:|---:|
| Native device J1 | 15.26 mm | 15.26 mm | <0.01 mm | 5.34 mm |
| PIO host J2 | 29.43 mm | 29.87 mm | 0.43 mm | 19.98 mm |

Copper lengths exclude the span across the series resistor body. The nominal 2-D quasi-static model puts the 0.24 mm / 0.16 mm sections near 95 Ω differential. The 90 Ω target is evaluated against the actual laminate and etched width. Prototype USB validation covers both plug orientations and operation with the target firmware. [RP2350 hardware design guide](https://datasheets.raspberrypi.com/rp2350/hardware-design-with-rp2350.pdf)

## QSPI and TDM

- The QSPI D3 branch now connects to the existing PSRAM escape through one fewer via. Total copper on the D3 net went from 30.86 mm to 27.29 mm. The QSPI escape and memory fanout were checked with the new through-via geometry.
- The RP2350-to-R22 frame-sync path went from 19.08 mm to 13.73 mm of copper. The wider spans of the QSPI and TDM runs use 0.20 mm tracks where clearance permits. The layouts retain short links to the existing clock and data source resistors.
- In2.Cu ground was added in slots 3 and 4 to support the return paths for backplane traffic on B.Cu. These zones stop at the existing cut corridors at x=140 mm and x=210 mm. Signal settling and timing across the populated and stacked backplane remain prototype measurements.

## Verification

KiCad 10.0.8 checked the refilled board and the extracted ZIP with zero PCB DRC violations, zero open connections, zero schematic ERC violations and zero schematic-to-PCB mismatches. All 435 vias are 0.65 mm diameter with 0.30 mm mechanical drills and 0.175 mm nominal annular rings. The attached fabrication rules are included with the project.

[Fabrication and routing audit](standard-audit.json) · [USB routing view](standard-usb.png) · [DRC report](drc.json) · [ERC report](erc.json)
