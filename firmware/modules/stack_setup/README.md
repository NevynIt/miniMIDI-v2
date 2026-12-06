# Stack Setup

**Owned state.** Node identity, staged schedule and generation; no runtime MIDI data.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/stack_setup/` |
| Placement | Base / MCU board · commissioning |
| Control | `commission(node, slotPlan), resetLease(), verifyAssignment()` |
| Inputs | Discovery inventory, capability response and schedule hash via selected I²C during commissioning. |
| Outputs | Stages verified slot/epoch assignments in TDM I/O. Live arm, health and application messages then travel on TDM. |

## First implementation

Discover MCU identity through the available inventory and stage the node ID, epoch and writer plan over the selected commissioning path. Confirm the plan before opening runtime transmission.

## Acceptance fixture

An emulated Base and Processing follower verify schedule readback, duplicate-slot rejection and silent reset/rejoin. The addressed future-frame arm succeeds over TDM for the staged epoch.

## Related sequences

- [08 · Boot safely and discover a stack](../../../docs/firmware-atlas.html#cold-boot/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/stack_setup) · [All briefs](../../module-briefs.md)
