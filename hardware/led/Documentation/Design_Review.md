# A1 design review

## Schematic and layout

- The schematic retains 64 bypass capacitors and the original Base A1 interface. Power flags identify the external stack supply, the selected matrix supply, and common ground. The two selector center pins preserve physical separation of the two sources and the two signal drivers. The LDO output drives the discovery rail.
- LED centers span 17.5–52.5 mm in X and 7.5–42.5 mm in Y with exact 5.000 mm pitch. Alternating row orientation, serpentine order, 180° map, mounting holes, and the mating and expansion header coordinates match the handoff. J100 and J101 are underside male headers. The KiCad angles reflect the actual flip convention. Their pin order is unchanged.
- The footprint rotation repair recreates placements from the local footprint library. TI PW0016A uses 1.50 × 0.45 mm lands, on 0.65 mm pitch and 5.80 mm between pad columns. TI DBV0005A uses 1.10 × 0.60 mm lands on 0.95 mm pitch with 2.60 mm between columns. The EEPROM uses the manufacturer’s narrow JEDEC SOIC geometry. The LED footprint follows Worldsemi’s top-view numbering and 0.70 mm land dimensions. Confirm physical tape orientation and stencil registration before populating 64 devices.
- The capacitor and LED are on the top face, with short local power links. The rotated rows use the space beneath the LED to reach its positive bypass pad. The continuous front selected-power pour supplies all pixels, and the bottom ground pour supplies the local bypass and LED returns. The low-current interface traces stay mainly in the edge corridors. The EEPROM and its bypass sit near the I²C mux, and the data selector is on the left near its buffer.
- Digital checks assume the project’s 0.20 mm tracks and preferred copper clearance, 0.70/0.30 mm through vias, 0.40 mm copper-to-edge, 0.30 mm hole-to-copper, 0.45 mm hole-to-hole, and a 0.10 mm mask web. The board is intended for nominal 1.6 mm FR-4 with 35 µm copper and a flat solderable finish for the 2020 LED. Confirm the selected supplier’s stackup, solder mask, via tenting, and stencil process when preparing the prototype.
- The candidate radial bulk capacitor is Panasonic EEUFR1A101, 100 µF, 10 V, 5 mm diameter, 11 mm can height and 2 mm straight lead pitch. Harwin M20-999 series board headers (1.02 mm finished hole target) and M7567-05 shunts have 3 A catalog ratings under specified conditions. The M20-1060400 cable housing with matching M20-1180042 contacts is a candidate expansion mate. Mating depth, connector derating, and 11 mm capacitor clearance must be checked in the actual stack. Use the same cable/supply qualification for combined or pass-through loads.

## Electrical decisions

The Worldsemi V6 datasheet specifies 5 mA per color at nominal operation, giving 0.96 A for 64 white LEDs before allowance for tolerance, idle current, discovery, or other modules. Use a regulated 5 V source with current limiting and verify 5.3 V is never exceeded at the LEDs. The Base A1 limiter target is approximately 1.3 A shared and remains provisional. Use measured load to set the firmware ceiling. Verify C122 inrush in both source modes, including any downstream panels. See the copper-only estimate in the verification directory.

Run 800 kbit/s with MSB-first GRB and a reset low period longer than 280 µs. A first bench target is 350 µs. Match high/low times to the exact V6 datasheet and verify them at D1 and the last pixel. For a terminal in an alternated slot/level, apply the firmware orientation rule from the original interface. The RGB output is driven by the last pixel, through R122. The intended cable is OUT-to-IN with a common ground. The parallel connectors create an unused branch when one connector is occupied. Scope it with the longest intended link and check both orientations before qualifying a harness.

U110 is powered by selected 5 V. TI specifies input leakage at VCC from 0 to 5.5 V under the table’s test conditions. Its output is tied to the first pixel through R120, and OE is permanently enabled. The buffer must therefore be tested during slow ramps and brownouts. Fault isolation depends on the specified wiring, source limits and power-up behavior. The unpowered TCA9546A and shared reset behavior also depend on Base A1 sequencing. Limit initial discovery to 100 kHz, with one upstream branch and one module channel selected. Verify RESET and no backfeed when base power is absent and external LED power is present.

## References used

- [KiCad 10 Schematic Editor guide](https://docs.kicad.org/10.0/en/eeschema/eeschema.html)
- [KiCad 10 PCB Editor guide](https://docs.kicad.org/10.0/en/pcbnew/pcbnew.html)
- [TI layout note, sections 4.5 and 4.7 on local decoupling and return paths](https://www.ti.com/lit/an/swra640h/swra640h.pdf)
- [Worldsemi WS2812C-2020-V6 datasheet](https://datasheet.lcsc.com/datasheet/pdf/8c7f104c99e52e4adb687ae84e594e95.pdf?productCode=C55109522)
- [TI TCA9546A](https://www.ti.com/lit/ds/symlink/tca9546a.pdf), [SN74AHCT1G125](https://www.ti.com/lit/ds/symlink/sn74ahct1g125.pdf), [TLV755P](https://www.ti.com/lit/ds/symlink/tlv755p.pdf)
- [Microchip AT24C02C](https://ww1.microchip.com/downloads/en/DeviceDoc/Atmel-8700-SEEPROM-AT24C01C-02C-Datasheet.pdf)
- [Panasonic EEUFR1A101](https://na.industrial.panasonic.com/products/capacitors/aluminum-electrolytic-capacitors/series/83367/model/83603)
- [Harwin expansion header](https://www.harwin.com/products/M20-9990445), [selector header](https://www.harwin.com/products/M20-9990345), [shunt](https://www.harwin.com/products/M7567-05), [cable housing](https://www.harwin.com/products/M20-1060400), [crimp contact](https://www.harwin.com/products/M20-1180042)
- [AISLER 2L design rules](https://community.aisler.net/t/2-layer-1-6-mm-35-m-hasl-design-rules/3735) and [JLCPCB manufacturing capabilities](https://jlcpcb.com/capabilities/Capabilities)
