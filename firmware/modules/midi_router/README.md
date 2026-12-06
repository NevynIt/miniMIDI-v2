# MIDI Router

**Owned state.** Local port registry, owned routes, endpoint generations and note-release ledger.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/midi_router/` |
| Placement | Base, optional Processing · service |
| Control | `bindPort(), setRoutes(), gateRoutes(), ingest(event)` |
| Inputs | Timestamped MIDI and port lifecycle from local adapters, TDM ingress and internal sources; edits from the owner Session. |
| Outputs | Panel traffic to surfaces, addressed musical events to local/remote instruments and MIDI outputs, timed local voice events to Audio Graph; route results to its Session. |

## First implementation

Implement Base route ownership, generation-aware ports and explicit panel versus musical destinations. Track the originally delivered note, source and destination for scoped release.

## Acceptance fixture

Replay a transpose route and a simultaneous plain route. Hold sustain, edit a route, detach one input and reconnect it. Each admitted voice gets the correct release and the other input keeps playing.

## Related sequences

- [01 · APC controls routes and synths](../../../docs/firmware-atlas.html#apc-base/sequence)
- [02 · APC plugged into Processing](../../../docs/firmware-atlas.html#apc-processing/sequence)
- [03 · DIN piano, sustain and Base synth](../../../docs/firmware-atlas.html#piano-sustain/sequence)
- [04 · Two independent key-light views](../../../docs/firmware-atlas.html#key-lights/sequence)
- [05 · Two button banks and OLEDs](../../../docs/firmware-atlas.html#dual-panels/sequence)
- [06 · Browser reconnect and parameter edit](../../../docs/firmware-atlas.html#web-midi/sequence)
- [07 · Split and transpose MIDI to two outputs](../../../docs/firmware-atlas.html#midi-split/sequence)
- [10 · Apply a patch while a key is held](../../../docs/firmware-atlas.html#apply-patch/sequence)
- [12 · Clocked pattern playback and Stop](../../../docs/firmware-atlas.html#sequencer-clock/sequence)
- [14 · Disconnect, release and rebind](../../../docs/firmware-atlas.html#detach-cleanup/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/midi_router) · [All briefs](../../module-briefs.md)
