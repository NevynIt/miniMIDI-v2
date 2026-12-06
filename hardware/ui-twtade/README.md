# UI A1 TWTADE

This two-layer UI A1 board uses twelve nominal 6 × 6 × 5 mm through-hole tactile switches. The footprint assumes four leads on a 6.5 × 4.5 mm pattern with 1.0 mm plated holes. The OLED connects to a four-pin I²C header. [TWTADE kit](https://www.amazon.com/dp/B07C7211PJ)

Before committing to the batch, confirm the lead counts, pitches, and pair orientation on a switch from the kit. Check that the nominal 5 mm actuator, 0.7 mm taller than the original, has clearance and full travel in the panel. Check a sample on the board at the switch circuit's roughly 0.7 mA closed current. For SMT assembly, leave SW1–SW12 for hand soldering. Three boards take 36 switches before spares.

[KiCad project](miniMIDI_Buttons_OLED_A1_TWTADE.kicad_pro) · [Gerbers and drill files](fabrication/UI_A1_TWTADE_Gerbers.zip) · [BOM](bom.csv) · [Placement](placement.csv) · [ERC](verification/ERC.json) · [DRC and schematic parity](verification/DRC.json)
