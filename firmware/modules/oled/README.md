# OLED Output

**Owned state.** Pending framebuffer, dirty regions and bus progress.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/oled/` |
| Placement | Base · service · per display |
| Control | `configure(selectedDevice, geometry), submitFrame(frame)` |
| Inputs | DisplayFrame and selected I²C lease. |
| Outputs | Bounded dirty-region transactions to Stack I²C; readiness or error to the surface. |

## First implementation

Configure one display geometry and send dirty regions in small bounded I²C chunks. Coalesce obsolete frames while the current transfer completes.

## Acceptance fixture

A fake OLED receives a known changed region followed by two superseding frames. Verify selected path, correct chunk order, and a pending button read serviced between chunks.

## Related sequences

- [05 · Two button banks and OLEDs](../../../docs/firmware-atlas.html#dual-panels/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/oled) · [All briefs](../../module-briefs.md)
