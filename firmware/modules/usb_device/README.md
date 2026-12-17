# USB Device

**Owned state.** Native USB descriptors, cables, receive/transmit queues and connection generation.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/usb_device/` |
| Placement | Base / Processing · computer-facing |
| Control | `configure(descriptors), service(), sendMidi(endpoint, event)` |
| Inputs | USB MIDI packets from computer; normalized outgoing MIDI from Patchbay. |
| Outputs | Normalized MidiEvent and PortAttached/PortDetached to Patchbay; USB MIDI packets to computer; CDC diagnostics on its own interface. |

## First implementation

Bring up the computer-facing USB Device with MIDI 1.0 and CDC diagnostics. Assign explicitly named music and panel endpoints where the profile supports both.

## Acceptance fixture

An enumeration and packet fixture covers the computer-to-Base direction, MIDI round trip, separate CDC traffic and detach followed by a fresh connection generation.

## Related sequences

- [06 · Browser reconnect and parameter edit](../../../docs/firmware-atlas.html#web-midi/sequence)
- [07 · Split and transpose MIDI to two outputs](../../../docs/firmware-atlas.html#midi-split/sequence)
- [14 · Disconnect, release and rebind](../../../docs/firmware-atlas.html#detach-cleanup/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/usb_device) · [All briefs](../../module-briefs.md)
