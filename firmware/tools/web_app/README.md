# Browser Surface

**Owned state.** Selected ports, page, UI focus and provisional editor state.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/tools/web_app/` |
| Placement | Computer · Web MIDI |
| Control | `connect(), selectPorts(), requestRefresh()` |
| Inputs | Human gestures, Web MIDI port events and acknowledged panel MIDI. |
| Outputs | Panel Note/CC to the board USB device and visible rendering of confirmed state. |

## First implementation

Bind the computer's Web MIDI ports to the published board panel protocol. Render confirmed route and synth settings with a visible pending or disconnected state.

## Acceptance fixture

With fake ports, test access denial, port selection, a route edit, cutoff readback and reconnect. The browser requests a new snapshot and drops events from the departed port generation.

## Related sequences

- [06 · Browser reconnect and parameter edit](../../../docs/firmware-atlas.html#web-midi/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/web_app) · [All briefs](../../module-briefs.md)
