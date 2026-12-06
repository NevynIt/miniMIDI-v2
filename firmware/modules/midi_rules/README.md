# MIDI Rules

**Owned state.** Bounded transform state per route instance.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/midi_rules/` |
| Placement | Base / Processing · service |
| Control | `prepare(instructionList), reset(), transform(event)` |
| Inputs | MidiEvent and locally prepared instruction list from the active route. |
| Outputs | Bounded list of transformed events to Router; may filter all results. |

## First implementation

Implement a bounded operation list for key range, transpose and channel mapping. Validate the plan before playback and publish an explicit expansion bound.

## Acceptance fixture

Golden fixtures cover both split branches, pitch outside 0–127, velocity-zero Note On, channel mapping and a rejected program whose expansion exceeds the configured bound.

## Related sequences

- [07 · Split and transpose MIDI to two outputs](../../../docs/firmware-atlas.html#midi-split/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/midi_rules) · [All briefs](../../module-briefs.md)
