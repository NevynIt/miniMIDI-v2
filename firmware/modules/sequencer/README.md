# Sequencer

**Owned state.** Pattern/step state and pending work for one playback epoch.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/sequencer/` |
| Placement | Base · service |
| Control | `loadPattern(), armTrack(), cancelEpoch()` |
| Inputs | TransportWindow and epoch state from Transport; patterns and track configuration. |
| Outputs | Timestamped MidiEvent and CancelSourceEpoch to Router under an explicit sequencer source identity. |

## First implementation

Implement one fixed-capacity pattern and schedule it from a Transport window. Emit playback through the Router with a distinct source and epoch.

## Acceptance fixture

Start a one-bar fixture, stop with queued steps and restart. The old epoch is cancelled, only sequencer-owned voices are released and live playing continues.

## Related sequences

- [12 · Clocked pattern playback and Stop](../../../docs/firmware-atlas.html#sequencer-clock/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/sequencer) · [All briefs](../../module-briefs.md)
