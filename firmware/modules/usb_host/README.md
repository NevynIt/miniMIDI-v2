# USB Host

**Owned state.** PIO USB host state, device/cable mapping, queues and generations.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/usb_host/` |
| Placement | Two-slot Base / Four-slot Base / Processing · instrument-facing |
| Control | `configure(qualifiedProfile), service(), sendMidi(endpoint, event)` |
| Inputs | Packets and attach/detach from USB instruments; outbound MidiEvent from Patchbay. |
| Outputs | Normalized MIDI and endpoint lifecycle to Patchbay; encoded packets to APC, piano or synth. |

## First implementation

Bring up the instrument-facing PIO USB host with a qualified clock, PIO lease and VBUS profile. Map enumerated device cables to normalized endpoint identities.

## Acceptance fixture

Connect an APC Key 25 mk2 and a second instrument. Capture panel and keybed traffic separately, send LED feedback to the correct cable, then detach while notes are held and verify the retired generation.

## Related sequences

- [01 · APC controls routes and synths](../../../docs/firmware-atlas.html#apc-base/sequence)
- [02 · APC plugged into Processing](../../../docs/firmware-atlas.html#apc-processing/sequence)
- [04 · Two independent key-light views](../../../docs/firmware-atlas.html#key-lights/sequence)
- [06 · Browser reconnect and parameter edit](../../../docs/firmware-atlas.html#web-midi/sequence)
- [07 · Split and transpose MIDI to two outputs](../../../docs/firmware-atlas.html#midi-split/sequence)
- [12 · Clocked pattern playback and Stop](../../../docs/firmware-atlas.html#sequencer-clock/sequence)
- [14 · Disconnect, release and rebind](../../../docs/firmware-atlas.html#detach-cleanup/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/usb_host) · [All briefs](../../module-briefs.md)
