# Web MIDI Surface

**Owned state.** Published Note/CC surface map and binding to one logical panel port.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/web_surface/` |
| Placement | Base · service |
| Control | `configure(panelEndpoints, mapping), resync()` |
| Inputs | Panel MIDI via Patchbay; SurfaceSnapshot and edit results from Session. |
| Outputs | Typed session intents; revision-linked feedback encoded into panel MIDI and sent through Patchbay. |

## First implementation

Define one board-side Web MIDI panel mapping for readback, route selection and a synth parameter. Bind the input and feedback endpoints by role.

## Acceptance fixture

A stub client reconnects with a new generation and requests a complete projection. A cutoff edit returns the applied value on the feedback port after the synth acknowledgement.

## Related sequences

- [06 · Browser reconnect and parameter edit](../../../docs/firmware-atlas.html#web-midi/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/web_surface) · [All briefs](../../module-briefs.md)
