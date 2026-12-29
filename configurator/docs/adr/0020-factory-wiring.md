# Count factory wiring as connected

For a standard miniMIDI assembly, the PCB traces and the connections made by the stack connectors are already part of the design. Show their full paths in the diagrams, pin inventory and firmware handoff. The assembly checklist should ask the builder only about wiring they need to add.

A custom board may reuse a complete miniMIDI assembly. Preserve the built-in paths inside it and track only the added or changed wiring. Opening a saved design must preserve edits. Rebuilding the entire stack from its original recipe would lose them.

## Connection and verification answer different questions

A trace explains how a connector is wired. It cannot tell us whether a card is inserted, a jumper is set correctly, or a codec works. A fixed trace stays connected even when its peripheral fails a test.

The [verification workflow](0009-hardware-drafts.md#verify-declared-wiring) should connect through the primary board, discover supported components on declared routes and compare the results with the project. Separate identity checks, functional tests and user confirmation. A reply from a module EEPROM establishes its declared type. It cannot establish that its analogue output works.

## Replay for the hardware editor

- Open the [dual Compute design](../../web/designs/compute-pair.yaml). Its 25 logical connections contain 61 signal entries. All built-in connections should be visible with zero jumper wires to fit. Reopen the saved project and check that none acquired a verification result.
- Add an external OLED to a bare Pico as in the [Pico design](../../web/designs/pico-display.yaml). Both SDA and SCL still need manual wiring. Mark one and reopen to check that only the second remains.
- Add custom wiring alongside a standard board. A change to a physical endpoint must invalidate any check on the old path. A missing peripheral should appear in the verification results, separate from the wiring checklist.

The [checklist](../../web/assembly.mjs) now separates factory paths from jumpers. The [first live diagnostic](../../evidence/H29.md) is limited to the Wired R9 pair and its declared display. Other assemblies support manual observations. Generic Base enumeration and individual expansion tests remain future work.
