# Panel Surface

**Owned state.** Page, focus and mapping for a physical UI instance.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/panel_surface/` |
| Placement | Base · service · per panel |
| Control | `configure(gestureMap, displays), refresh()` |
| Inputs | ButtonEdge from Button Bank and committed SurfaceSnapshot from Session. |
| Outputs | Typed edits to Session; DisplayFrame to OLED or matrix view to Pixel Output. |

## First implementation

Map one Button Bank's edges to local navigation or typed Session edits. Render its view from its local page and the owner's acknowledged state.

## Acceptance fixture

Two panel instances browse different pages. A route edit from one produces one accepted action and consistent committed state on both panels while their page selection remains independent.

## Related sequences

- [05 · Two button banks and OLEDs](../../../docs/firmware-atlas.html#dual-panels/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/panel_surface) · [All briefs](../../module-briefs.md)
