# Sequencer

**Owned state.** Pattern/step state and pending work for one playback epoch.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/sequencer/` |
| Placement | Base · service |
| Control | `loadPattern(), armTrack(), cancelEpoch()` |
| Inputs | TransportWindow and epoch state from Transport; patterns and track configuration. |
| Outputs | Timestamped MIDI events under an explicit sequencer source identity. |

## First implementation

Implement one fixed-capacity pattern and schedule it from a Transport window. Emit playback through the Patchbay with a distinct source and epoch. See the [sequencer scope](../../../labs/sequencer/SCOPE.md#what-belongs-here) for recording, playback, automation and timed processor roles on one clock.

## Acceptance fixture

Start a one-bar fixture, stop with queued steps and restart. Follow [Stop up to handoff](../../../labs/orchestration/docs/adr/0002-stop-at-handoff.md). Cancel fresh steps still in the sequencer. Preserve accepted events, outstanding releases and triggered echoes. Emit through current wiring while live playing continues.

## Related sequences

- [12 · Clocked pattern playback and Stop](../../../docs/firmware-atlas.html#sequencer-clock/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/sequencer) · [All briefs](../../module-briefs.md)
