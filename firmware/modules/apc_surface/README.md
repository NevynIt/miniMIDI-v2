# APC Controller

**Owned state.** APC model/map, local page and last rendered pad state.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/apc_surface/` |
| Placement | Base / Processing · service |
| Control | `configure(model, panelIn, feedbackOut), refresh()` |
| Inputs | Panel-cable MidiEvent from Router, accepted/rejected edits and SurfaceSnapshot from Session or its proxy. |
| Outputs | Typed route and synth edits addressed to the owning Session. Panel feedback MIDI returns through the Router to the APC LEDs. Keybed MIDI enters the Router separately. |

## First implementation

Decode APC Key 25 mk2 panel gestures into typed setting and route edits. Encode LED feedback from the acknowledged owner revision. Keep panel and keybed identities explicit.

## Acceptance fixture

Replay a route pad and cutoff knob trace. Confirm typed requests and the expected pad LED update. A keybed Note On reaches its musical route independently of the panel controller.

## Related sequences

- [01 · APC controls routes and synths](../../../docs/firmware-atlas.html#apc-base/sequence)
- [02 · APC plugged into Processing](../../../docs/firmware-atlas.html#apc-processing/sequence)
- [14 · Disconnect, release and rebind](../../../docs/firmware-atlas.html#detach-cleanup/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/apc_surface) · [All briefs](../../module-briefs.md)
