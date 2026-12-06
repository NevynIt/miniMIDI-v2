# A1 prototype verification

These prototype checks cover the refilled two-layer board and its schematic before schematic sheets were consolidated. The [active schematic PDF](../../../docs/product-guide/schematics/led.pdf) has three sheets.

| Check | Result |
| --- | --- |
| Electrical rules | 0 violations |
| PCB design rules | 0 violations |
| Unconnected items | 0 |
| Schematic and PCB parity | 0 mismatches |
| Board outline | 69.8 × 50 mm closed outline |
| Fixed interfaces | 28 underside contacts and both mirrored expansion connectors match the original pin coordinates |
| Matrix | 64 LEDs, 5.000 mm pitch, 63 inter-pixel links, 64 populated bypass positions |
| Drills | 151 plated 0.30 mm vias, two plated 0.80 mm bulk-capacitor holes, 42 plated 1.02 mm connector holes, four non-plated 2.20 mm mounting holes |
| Plot generation | Front and back copper, mask and silkscreen, front paste and profile exported. Separate plated and non-plated drill exports checked against the board. |

The prototype package includes review plots. The manufacturing plot set is held pending the fit, electrical and thermal checks in the bench procedure.

## Estimated DC drop

The model predates the side-edge trim and solves the original routed and filled copper geometry at a 0.10 mm grid with nominal 35 µm copper, ideal supply and selector contacts, and 15 mA at each of 64 LED positions. It includes a simple plated-barrel resistance for through connections. The 0.125 mm mesh gave totals within 2 mV of the finer mesh.

| Source | Feed to selector | Selected rail, worst pixel | Return, worst pixel | Maximum combined drop |
| --- | ---: | ---: | ---: | ---: |
| Stack | 28.7 mV | 2.8 mV | 0.6 mV | 32.1 mV |
| External left | 18.4 mV | 2.8 mV | 1.5 mV | 22.8 mV |
| External right | 22.1 mV | 2.8 mV | 2.4 mV | 27.3 mV |

The modeled drops cover board copper. The shunt, connectors, wiring, base limiter and transient effects require measurements.
