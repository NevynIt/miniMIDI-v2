# Transport

**Owned state.** Tempo, beat position, clock source and transport epoch.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/transport/` |
| Placement | Base · service |
| Control | `setTempo(), selectClock(), start(), stop()` |
| Inputs | Clock/Start/Stop MIDI from the selected Patchbay port; edits from Session. |
| Outputs | TransportWindow and epoch changes to Sequencer; readback to Session. |

## First implementation

Provide a monotonic musical timeline with internal timing and one selectable external MIDI clock. Define epochs for Start, Stop and clock loss.

## Acceptance fixture

An injected clock drives Start, tick bursts, Stop and a source timeout. Confirm stable musical position within the admitted jitter profile and a new epoch on restart.

## Related sequences

- [12 · Clocked pattern playback and Stop](../../../docs/firmware-atlas.html#sequencer-clock/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/transport) · [All briefs](../../module-briefs.md)
