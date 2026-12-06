# Stack I²C

**Owned state.** Controller and mux selection, transaction ordering and recovery.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/stack_i2c/` |
| Placement | Base · service |
| Control | `submit(selectedPath, transaction), resetBranch(path)` |
| Inputs | Path, I²C address, read/write span, deadline; physical IRQ as a service hint. |
| Outputs | Completion, data or failure to Discovery, commissioning, Buttons, OLED and Codec Config. |

## First implementation

Serialize one selected path and transaction per I²C controller. Implement bounded retry and branch recovery. Give pending button reads priority at each OLED chunk boundary.

## Acceptance fixture

A mocked bus verifies mux ordering with repeated downstream addresses and a stuck selected branch. A queued button read runs before the next OLED chunk and recovers after a timed-out transfer.

## Related sequences

- [05 · Two button banks and OLEDs](../../../docs/firmware-atlas.html#dual-panels/sequence)
- [08 · Boot safely and discover a stack](../../../docs/firmware-atlas.html#cold-boot/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/stack_i2c) · [All briefs](../../module-briefs.md)
