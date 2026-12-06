# miniMIDI RGB terminal · A1

Open **miniMIDI_LED_A1.kicad_pro** in KiCad 10. The schematic has one sheet for control and power and two sheets for the pixel cascade. The project also includes the routed two-layer PCB and its symbol and footprint libraries. The terminal has an 8 × 8 WS2812C-2020-V6 array, a selectable stack or external LED supply, and a separate stack-powered discovery circuit.

| File or directory | Contents |
| --- | --- |
| `Documentation/` | Layer plots, design review, and bench procedure |
| `Verification/` | Native KiCad reports and geometric/electrical review data |
| `bom.csv` | Reference-level prototype BOM and sourcing |
| `placement.csv` | Native board coordinates and rotations for every footprint |
| `pin_connections.csv` | Schematic connectivity, including deliberate no-connects |
| `Interface/` | Base A1 mating pinout, actual header coordinates, expansion wiring, and firmware pixel map |

**Prototype status.** Electrical design, routing, and digital checks are documented in the package. Assembly fit, loaded voltage, temperature, inrush, timing, and powered-off leakage have to be measured on hardware. Production plot files are held pending prototype validation. See the [current schematic PDF](../../docs/product-guide/schematics/led.pdf).

## Jumper settings

Power down all sources before moving a shunt, changing stack connections, or wiring an expansion board. Use one two-contact shunt on each selector.

| Selector | 1–2 (default) | 2–3 | Open |
| --- | --- | --- | --- |
| JP110 LED power | Stack 5 V | External 5 V | LED supply disconnected |
| JP111 data | Base TERM0 | Expansion RGB IN | Input held low |
| JP100 EEPROM | Bridge to provision | — | Normal write protection |

The side headers expose the same signals. Pin 1 is external 5 V, pin 2 is ground, pin 3 is RGB IN, and pin 4 is RGB OUT. Chain a source OUT to the downstream IN with a common return. Use one regulated, independently current-limited external source on the shared 5 V bus. For separately supplied panels, distribute power separately and omit the 5 V wire between panels. Put the downstream data selector on 2–3. Discovery remains on stack 5 V in either LED power mode.
