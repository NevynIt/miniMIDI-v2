# Audio Graph

**Owned state.** Active block plan, sample timeline, buffers and process scheduling.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/audio_graph/` |
| Placement | Base / Processing · audio core |
| Control | `stagePlan(), activateAtBlock(), enqueueTimedEvent(), enqueueParameter()` |
| Inputs | Timed MIDI from Patchbay, staged revisions from the local Session, AudioBlock/BlockDeadline from TDM I/O. |
| Outputs | Calls synth and effect operators, writes PCM to TDM I/O, sends sounding-note/readiness/applied-state projections, and forks a bounded recorder tap. |

## First implementation

The [Patchbay](../patchbay/README.md) chooses the connections and order of attached effects. The Audio Graph owns the work of mixing and rendering those connections. Run the prepared block schedule and pass frame-offset events to the synth and effects. Coordinate plan swaps at an audio boundary and expose bounded readback and recording taps.

## Acceptance fixture

Render a deterministic 48 kHz, 64-frame fixture. Place notes at known offsets, change a parameter, activate a second plan and inject a missed deadline. Verify block order, applied revision and safe fallback.

## Related sequences

- [01 · APC controls routes and synths](../../../docs/firmware-atlas.html#apc-base/sequence)
- [02 · APC plugged into Processing](../../../docs/firmware-atlas.html#apc-processing/sequence)
- [03 · DIN piano, sustain and Base synth](../../../docs/firmware-atlas.html#piano-sustain/sequence)
- [04 · Two independent key-light views](../../../docs/firmware-atlas.html#key-lights/sequence)
- [06 · Browser reconnect and parameter edit](../../../docs/firmware-atlas.html#web-midi/sequence)
- [08 · Boot safely and discover a stack](../../../docs/firmware-atlas.html#cold-boot/sequence)
- [10 · Apply a patch while a key is held](../../../docs/firmware-atlas.html#apply-patch/sequence)
- [12 · Clocked pattern playback and Stop](../../../docs/firmware-atlas.html#sequencer-clock/sequence)
- [13 · Run a stereo effect on Processing](../../../docs/firmware-atlas.html#remote-effect/sequence)
- [14 · Disconnect, release and rebind](../../../docs/firmware-atlas.html#detach-cleanup/sequence)
- [15 · Record a performance to microSD](../../../docs/firmware-atlas.html#record-to-sd/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/audio_graph) · [All briefs](../../module-briefs.md)
