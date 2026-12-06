# Session

**Owned state.** Local published revisions and enabled domains. Base owns global routes/transport. Processing owns the synth/effect settings of its local engines.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/session/` |
| Placement | Base / Processing · one per active owner |
| Control | `setRouteEnabled(RouteAddr), setSynthParameter(SynthAddr, SynthParam), setEffectParameter(EffectAddr, EffectParam)` · `typed domain reads` |
| Inputs | Typed edits and addressed TDM requests; prepared local plan, render acknowledgements and domain readbacks. |
| Outputs | Local typed writes and readback with owner node, domain revision and intent ID. A remote surface receives an owner projection. |

## First implementation

Instantiate separate Sessions on Base and Processing with typed route, synth, effect, transport and recording addresses as enabled by each role. Publish a setting once its owner applies it.

## Acceptance fixture

Run two fake board owners. Send a Base route edit and a Processing cutoff edit, fail an expected-revision check and replay an intent. The correct owner applies each valid change once and returns the committed result.

## Related sequences

- [01 · APC controls routes and synths](../../../docs/firmware-atlas.html#apc-base/sequence)
- [02 · APC plugged into Processing](../../../docs/firmware-atlas.html#apc-processing/sequence)
- [05 · Two button banks and OLEDs](../../../docs/firmware-atlas.html#dual-panels/sequence)
- [06 · Browser reconnect and parameter edit](../../../docs/firmware-atlas.html#web-midi/sequence)
- [09 · Compile, import and reject a bad patch](../../../docs/firmware-atlas.html#import-patch/sequence)
- [10 · Apply a patch while a key is held](../../../docs/firmware-atlas.html#apply-patch/sequence)
- [11 · Save and recover after interrupted flash](../../../docs/firmware-atlas.html#save-recovery/sequence)
- [12 · Clocked pattern playback and Stop](../../../docs/firmware-atlas.html#sequencer-clock/sequence)
- [13 · Run a stereo effect on Processing](../../../docs/firmware-atlas.html#remote-effect/sequence)
- [14 · Disconnect, release and rebind](../../../docs/firmware-atlas.html#detach-cleanup/sequence)
- [15 · Record a performance to microSD](../../../docs/firmware-atlas.html#record-to-sd/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/session) · [All briefs](../../module-briefs.md)
