# A3 routing handover · earlier engineering checkpoint

See [START_HERE.md](START_HERE.md) for the active Processing A3 layout and saved verification. The notes below record findings from an earlier routing pass.

**Disposition: engineering checkpoint. Do not fabricate or power up from this package.** Open `miniMIDI_Processing_A3.kicad_pro` in KiCad 10.0.8. The schematic, board, local symbol and footprint libraries, project settings, custom rules and filled copper zones are included. Use this A3 package as the working source; the original A2 geometry and earlier A3 draft are superseded.

## What this pass fixed

- Closed the RP2350 VREG_VIN feed (U1.49), VREG_PGND return (U1.47) and exposed-pad ground (U1.61), without opening the existing +1V1, VREG_LX or filtered VREG_AVDD nets. Do not replace these with longer generic routes. The PGND neck drops to the In1.Cu plane near the pin; review the switch-loop return and decoupling with the regulator reference layout before sign-off.
- Added plane drops that close the MCU exposed-pad, U9 ESD ground, and the isolated ground serving Y1.2/C5.1/C4.1. Removed three obsolete single-layer-connected vias on SD_MOSI, USB_PHY_P and FLASH_CS_N; reran KiCad to confirm no new opens.
- Preserved the A3 GPIO allocation, board outline, stack positions, and stack connector net assignment. J104/J105 are DNP. The schematic is unchanged from the A3 draft.

## What still needs work, in order

1. **Power and returns first.** Seven disconnected ground groups remain. They are at Q2.2/R20.2, C18.2/C9.2, C22.2, U5.2, U10.9, C7.2 and C23.2. The exact coordinates are in `verification/ground-connectivity-audit.txt`. KiCad names multiple isolated groups by the same zone origin, which is not the physical location of those grounds. Use short drops to the In1.Cu reference plane. Move or rip up blocking copper rather than forcing long returns. Prioritize U5 and the RP2350 bypass-cap grounds, then the USB mux enable and remaining returns. U10.9 is active-low output enable, so this ground is functional, not cosmetic.
2. **Finish QSPI_D1 and SD_CLK without regressing already connected power or memory.** U1.59 at (32.600, 21.5625) mm must join the connected U3.2/U4.2 branch; an accessible point on the current F.Cu branch is near (35.6024, 13.9797) mm. U1.29 at (37.400, 28.4375) mm needs J6.5 at (44.220, 42.325) mm. Reserve the nearby via exits for these prior to any bulk fanout. Where necessary re-site nearby passives or shift peripheral escapes. Preserve enough space to keep memory branches short and reference paths continuous.
3. **Reroute USB as pairs instead of accepting bulk-routed continuity.** Keep F.Cu over unbroken In1.Cu where practical. The short U1-to-series-resistors PIO segment is close in planar length, but PIO_SW_P/N and native USB are not qualified pairs. The geometry CSV contains centerline sums and via counts, not path lengths between nodes, electrical delay, or measured impedance. The large PIO_SW_P/N length difference is enough to reject that routing as-is. Rework mux and series resistor placement if needed, minimize layer changes, and keep Type-C duplicate-pin and ESD branches short.
4. **Close the optional expansion lanes last.** GP14/EXP_L0 is U1.18 -> J104.2 and GP15/EXP_L1 is U1.19 -> J104.3. Physically both are trapped beside the FS/BCLK escape. Reserve their channel before freezing that escape, but do not sacrifice clock/return quality to preserve them. Preserve J100–J103 geometry; verify the inherited isolated HEIGHT_NEXT0 bias on J103.10 against the actual stack.
5. Check candidate connector footprints against real drawings, mating height, accessible jumpers and hot-plate assembly; check +5 V distribution width, source-current and local-limit coordination, regulator temperature, and device/host startup. Then run fresh DRC, ERC, filled-zone checks, and schematic parity before producing manufacturing files.

## Experiments not merged

- One SD-clock route passed geometry checks after ripping the right-side expansion escape and a +3V3 branch, but it created an open at U1.30 and took about 31 mm with three vias. Another shorter trial stranded SD_CS_N. Neither is in this package; solve the QFN exit with SD_CLK, SD_CS_N and +3V3 considered together.
- A QSPI_D1 candidate closed that net after ripping QSPI_D2/D0, but did not restore every removed memory connection. Transplanting that route alone caused crossings and via conflicts. Reserve the neighboring D0/D1/D2 exits together and use a local placement/escape change instead.
- Existing native DRC still warns that the two bottom stack-header footprint instances differ from their library master. Do not auto-update them indiscriminately. Verify bottom-side orientation, pin-1 coordinates and the body against the mating hardware first.

## Fabrication reference, not a commitment

JLCPCB is a provisional quoting reference only. Keep the agreed project DRC and `verification/PROJECT_DRC.md` unchanged unless a confirmed fab capability calls for an explicit change. The 1.6 mm JLCPCB four-layer **JLC04161H-2116** option (0.1164 mm L1-to-L2 dielectric, 0.035 mm finished outer copper per published table) is an example to evaluate, not a committed stackup. Use the eventual manufacturer's actual materials, soldermask and geometry to compute the 90 Ω USB width/gap, and retune if the chosen fab differs. No quote, order, fabrication package or impedance sign-off is included.

- [JLCPCB stackup tables](https://jlcpcb.com/impedance)
- [JLCPCB impedance calculator](https://jlcpcb.com/pcb-impedance-calculator)
- [RP2350 hardware design guide](https://pip-assets.raspberrypi.com/categories/1214-rp2350/documents/RP-008280-DS-2-hardware-design-with-rp2350.pdf)

## Reproduce the checks

From the project directory (KiCad 10):
```sh
kicad-cli sch erc --format json -o erc-check.json miniMIDI_Processing_A3.kicad_sch
kicad-cli pcb drc --refill-zones --schematic-parity --format json -o drc-check.json miniMIDI_Processing_A3.kicad_pcb
```

Handover baseline: **11 open connections, zero other DRC errors, zero schematic-parity issues, zero ERC errors**. There are two DRC footprint warnings and 80 ERC warnings (mostly schematic endpoints off-grid). The netlist, exact DRC open list, physical ground-island map, BOM, GPIO map and routing geometry are under `verification/`.
