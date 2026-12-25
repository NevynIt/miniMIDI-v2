# miniMIDI v2 — PCB design rules

All dimensions in mm. Use standard low-cost PCB fabrication.

| Rule | Minimum | Preferred |
|---|---:|---:|
| Track width | 0.15 | 0.20 |
| Copper clearance | 0.16 | 0.20 |
| Via diameter | 0.65 | 0.65 |
| Via drill | 0.30 | 0.30 |
| Nominal via annular ring | 0.175 | — |
| Copper to routed board edge | 0.40 | — |
| Hole to unrelated copper (general) | 0.30 | — |
| Round non-plated locator hole (NPTH) to copper | 0.25 | — |
| Hole-to-hole clearance | 0.35 | — |
| Solder-mask web | 0.10 | — |
| Silkscreen stroke | 0.15 | — |
| Silkscreen text height | 1.00 | — |

- Prefer 0805 passives; 0603 minimum.
- Single-sided SMD placement is mandatory for hot-plate assembly. All SMD components on each PCB must be on the same side; copper routing on both sides is allowed.
- Only conventional mechanically drilled, plated through-vias are permitted. Blind vias, buried vias and microvias are prohibited. The minimum via drill is 0.30 mm. Maintain the minimum nominal annular ring for all via sizes.

Single-sided SMD placement, conventional through-vias and minimum via dimensions are mandatory and cannot be waived. Allow local exceptions to other rules within the selected manufacturer's capabilities (e.g. 0.30 mm same-net via hole spacing or 0.25 mm via-hole-to-unrelated-copper clearance where supported).

Supplier exceptions: AISLER economical 2L HASL requires 0.20 mm minimum tracks; use 0.70/0.30 mm preferred vias. JLCPCB requires 0.45 mm between component pad holes.
