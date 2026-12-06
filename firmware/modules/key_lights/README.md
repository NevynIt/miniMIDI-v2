# Key Lights

**Owned state.** Key-to-pixel map, orientation and selected view per instance.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/key_lights/` |
| Placement | Base · service · per view |
| Control | `configure(noteMap, physicalOrSoundingView), render(view)` |
| Inputs | PhysicalKeyView from Router or SoundingNoteView from Audio Graph; sustain and release state. |
| Outputs | PixelFrame to the particular Pixel Output assigned to this instrument. |

## First implementation

Map physical key state or sounding notes to a configured strip view. Handle orientation, transpose and held-by-sustain status from explicit projections.

## Acceptance fixture

With a +12 route, physical C4 lights one strip and sounding C5 lights another. Key release clears the physical view and pedal-up clears the sustained view.

## Related sequences

- [04 · Two independent key-light views](../../../docs/firmware-atlas.html#key-lights/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/key_lights) · [All briefs](../../module-briefs.md)
