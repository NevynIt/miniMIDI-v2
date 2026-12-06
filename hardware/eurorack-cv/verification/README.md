# Eurorack CV A0 verification

## Electrical and layout rules

KiCad 10 reports zero schematic ERC violations, zero PCB rule violations, zero unrouted connections and zero schematic-to-PCB mismatches. The PCB check used refilled zones and the Processing A3 rule severities, with no board-specific DRC exclusions. [Schematic ERC](schematic-erc.json) · [PCB DRC and parity](pcb-drc.json)

The saved board uses the 1.6 mm six-layer 7628 stackup with a 0.2104 mm outer dielectric. The project applies 0.15 mm minimum trace width, 0.16 mm minimum copper clearance and 0.65/0.30 mm plated through vias. All SMD footprints are on the top side. [Shared Processing design rules](../../processing/verification/PCB_DESIGN_RULES.md) · [JLCPCB stackup tables](https://jlcpcb.com/impedance)

## USB differential pairs

The short-edge header carries the RP2350A’s native USB device pair and VBUS. Each service-pair trace is 20.306 mm, and each PHY-side trace is 2.211 mm. Both sections run on the top copper layer with zero vias. All sampled points past the header launch have ground beneath them on In1.Cu. [USB routing measurements](layout-audit.json)

## QSPI, TDM and processor fanout

The QSPI clock measures 22.786 mm. The stack BCLK and FS nets measure 97.884 mm and 89.342 mm of total copper. All 60 electrically used RP2350 pads have attached traces. The audit records layers, via counts and trace widths for the critical nets. [Routing and processor pad measurements](layout-audit.json)

## Stack fit

The 69.8 × 50 mm outline, four mounting holes and stack connector pad maps follow Processing A3. Each long edge carries a CV input, gate/clock input, CV output and gate/clock output at 13 mm pitch. Their positions retain their signal type and direction after a 180° rotation. Mated height, solder tails, TS contact behavior and plug clearances still need an assembled fit check. [Mechanical measurements](layout-audit.json)
