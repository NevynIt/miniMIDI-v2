# Recorder

**Owned state.** Recording state, bounded chunk queue and dropout accounting.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/recorder/` |
| Placement | Base / Processing · service with audio tap |
| Control | `arm(tap, format), start(), stopAndFinalize()` |
| Inputs | Timestamped PCM from Audio Graph; start/stop from Session; SD completions. |
| Outputs | Bounded write/flush requests to SD Store; finalized-file or failed-take result and buffer status to Session. |

## First implementation

Attach a bounded PCM tap and write a WAV take through SD Store on the board that owns the recording. Keep file operations on the service side.

## Acceptance fixture

Feed an audio fixture through a simulated write stall, then Stop. Verify complete WAV framing and a durable close or explicit dropout/failure while the render loop keeps progressing.

## Related sequences

- [15 · Record a performance to microSD](../../../docs/firmware-atlas.html#record-to-sd/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/recorder) · [All briefs](../../module-briefs.md)
