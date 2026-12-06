# Discovery

**Owned state.** Inventory keyed by branch, height and provisioned module identity.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/discovery/` |
| Placement | Base · service |
| Control | `scan(profile), readInventory()` |
| Inputs | Selected I²C probe/read results and module descriptor bytes. |
| Outputs | Inventory with capability and health records for Boot and Resource Plan; absence or invalid descriptor status. |

## First implementation

Scan all allowed height addresses on each configured branch and validate the module descriptor. Publish physical location and provisioned identity as separate fields.

## Acceptance fixture

A fake stack has the same EEPROM address in two bays, a silent Spacer height and one malformed descriptor. The inventory includes later heights, distinguishes the bays and marks the bad device unavailable.

## Related sequences

- [08 · Boot safely and discover a stack](../../../docs/firmware-atlas.html#cold-boot/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/discovery) · [All briefs](../../module-briefs.md)
