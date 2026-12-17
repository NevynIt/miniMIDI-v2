# Choose what to record through routing

Jill wants the sequencer recorder to listen to one input port and keep every event that arrives, in order. The player chooses what reaches that port by connecting routes. This supports a solo take, any combination of sources and a generated part with the same recording operation.

## Consequences

The instrument and recorder can receive different performances. Sending three controls to Glass and only the knob to the recorder leaves the other two movements out of the take. A [source chain](../../../orchestration/docs/adr/0003-patch-sources-to-sinks.md) normally supplies its processed result. Choose the original source before Harmony to capture C while Glass receives a chord.

If the recording cable is pulled between C on and C off, only C on arrives. The patchbay adds no matching release. Any later editing or playback treatment of that take belongs to the sequencer.
