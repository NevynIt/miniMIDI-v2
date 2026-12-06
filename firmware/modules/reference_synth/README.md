# Reference Synth

**Owned state.** Voice allocation, pitch, envelopes and sustain behavior.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/reference_synth/` |
| Placement | Base / Processing · audio core · per instrument |
| Control | `prepare(spec, preset), applyParameter(), resetVoices()` |
| Inputs | Typed voice events including Note On/Off and CC64 with sample offsets, passed by Audio Graph. |
| Outputs | PCM and VoiceState, including finished voices, back to Audio Graph. |

## First implementation

Build the first bounded polyphonic instrument with an oscillator, envelope, voice allocation and sustain. Target eight voices for the initial benchmark.

## Acceptance fixture

Render a reference note sequence with sample offsets, repeated pitches, CC64 and voice stealing. Verify pitch, silence after release, and worst block time when all voices are active.

## Related sequences

- [01 · APC controls routes and synths](../../../docs/firmware-atlas.html#apc-base/sequence)
- [02 · APC plugged into Processing](../../../docs/firmware-atlas.html#apc-processing/sequence)
- [03 · DIN piano, sustain and Base synth](../../../docs/firmware-atlas.html#piano-sustain/sequence)
- [10 · Apply a patch while a key is held](../../../docs/firmware-atlas.html#apply-patch/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/reference_synth) · [All briefs](../../module-briefs.md)
