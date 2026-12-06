# miniMIDI Processing ESP32 A1

Open [the KiCad project](miniMIDI_Processing_ESP32_A1.kicad_pro) in KiCad 10.0.8. The 69.8 × 50 mm four-layer PCB takes an ESP32-S3-WROOM-1U-N8R2 for 2.4 GHz Wi-Fi and Bluetooth LE. The S3 hardware can act as the BLE central for a WARBL2. The USB-C device port supports standalone power, and the board provides optional SPI microSD and UART recovery pads. [ESP32-S3 module datasheet](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf) · [WARBL2 manual](https://warbl.xyz/WARBL2%20User%20Manual.pdf#page=10)

## Stack and power

The four stack headers and M2 holes use the Processing A3 locations, sides, orientations, and pad maps. The upper board mates after a 180° rotation. Upper B10 floats so the next board can pull up its lowest height bit. J100 and J101 are underside male headers. J102 and J103 are topside female sockets. [Processing A3](../processing/START_HERE.md) · [Stack schematic](03_Stack_and_discovery.kicad_sch)

JP1 is a three-pin power selector next to the microSD edge. Disconnect both supplies before moving the shunt.

| JP1 shunt | Power source | Use |
|---|---|---|
| 1–2 (STACK) | Stack 5 V | Fit in a powered stack. J1 can still carry USB data. |
| 2–3 (USB) | J1 USB-C VBUS | Detach the processor from the stack and plug J1 into a 5 V USB-C supply. |

Both settings feed the TPS2553 current limiter and AP63203 3.3 V regulator. The stack 5 V rail passes straight through the stack headers. A single shunt isolates USB VBUS from stack 5 V in either position. The VBUS comparator senses J1 in both modes with a nominal 3.99 V threshold. Use a 5 V USB-C supply rated for at least 1.5 A for first bring-up. USB host-port current and inrush are part of bus-powered firmware and bench qualification. [Power and USB schematic](02_USB_and_power.kicad_sch) · [Current limiter datasheet](https://www.ti.com/lit/ds/symlink/tps2553.pdf) · [USB device guide](https://docs.espressif.com/projects/esp-usb/en/latest/esp32s3/usb_device.html)

The height-strapped TCA9546A exposes the local I²C bus and the descriptor EEPROM at `0x50`. Bridge JP100 temporarily to provision the EEPROM, then clear the bridge for write protection. Local bias resistors release I²C reset and hold the ESP32's stack status inputs low when the board is detached. The base supplies the digital audio clock in a stack. The two independent active-high enables on U6 control drive onto MCU_D0 and CODEC_RX. Their external pull-downs hold the drivers off at reset. [Stack schematic](03_Stack_and_discovery.kicad_sch) · [U6 datasheet](https://www.ti.com/lit/ds/symlink/sn74lvc2g126.pdf)

## USB routing and fabrication

The USB pair uses 0.23 mm top-layer tracks and a 0.17 mm nominal coupled gap over In1.Cu ground. The Type-C duplicate contacts join at the receptacle with one local crossover on In2.Cu. All 235 sampled points on the wide top-layer sections have In1.Cu ground beneath them. The 1.898 mm PHY routes match. The complete contact-to-module paths have estimated length differences of 5.68 mm and 2.52 mm between the two conductors, depending on plug orientation. [USB path measurements](verification/board-audit.json)

The impedance model uses the standard 1.6 mm 7628 stackup with 0.2104 mm from L1 to L2. It estimates about 93–98 Ω differential on the uniform coupled segment depending on mesh and coplanar copper. The point-to-point planar route measurements include the individual connector breakouts. Confirm the final board house stackup and impedance when ordering. [Stock stackup and impedance calculator](https://jlcpcb.com/impedance)

All SMD placements are on the top side. Plated through-vias are 0.65 mm with a 0.30 mm drill. The WROOM exposed pad uses segmented paste windows clear of the drill barrels. Hand-fit JP1 after reflow. For a stack build, hand-fit the stack headers and connect the antenna before fitting the next board. A standalone-only build can omit the four stack connectors. J6 is optional. J5 and JP100 are service pads. [Supplied PCB rules](verification/PCB_DESIGN_RULES.md) · [Parts list](assembly/BOM.csv) · [Placement](assembly/top-placement.csv)

## Antenna and first-article checks

Route a short 50 Ω U.FL or I-PEX MHF I pigtail out toward the marked edge. Mount the 2.4 GHz antenna on a plastic wall or bracket outside the stack's PCB footprint, with clearance from USB cables, the buck inductor, metal hardware, and the analog jacks. Espressif used a 2.33 dBi monopole for module certification. Match the antenna conditions for the intended build and qualify performance with the full stack fitted. [Espressif antenna guidance](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf#page=43)

The [module STEP envelope](3dmodels/ESP32-S3-WROOM-1U-envelope.step) represents the package dimensions and gives an approximate location for the antenna connector. Dry-fit both mating orientations with the JP1 shunt, actual pigtail, USB plug, and microSD card. Measure cold-start current and 3.3 V droop during radio transmit from each supply. Check the inactive 5 V input for backfeed, USB enumeration in both plug orientations, audio bus contention during resets, and the radio link while the codec and LEDs are active.

## Reproduce the CAD checks

Run from the project directory.

```powershell
kicad-cli sch erc --format json --exit-code-violations -o verification/ERC.json miniMIDI_Processing_ESP32_A1.kicad_sch
kicad-cli pcb drc --refill-zones --save-board --schematic-parity --all-track-errors --severity-all --format json --exit-code-violations -o verification/DRC.json miniMIDI_Processing_ESP32_A1.kicad_pcb
```

The [board audit](verification/check_board.py) runs with KiCad Python and checks the physical stack interface against A3. The saved [DRC](verification/DRC.json) and [ERC](verification/ERC.json) report zero violations, unrouted connections, and schematic-to-PCB mismatches. First-article electrical and mechanical checks remain pending.
