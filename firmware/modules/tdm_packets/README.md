# TDM Packets

**Owned state.** Bounded per-source TX/RX streams, sequence, generation and dispatch by registered message type.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/tdm_packets/` |
| Placement | Base / Processing / TRS MIDI |
| Control | `sendMidi(EndpointAddr), setSynthParameter(SynthAddr), setRouteEnabled(RouteAddr), publishStatus()` |
| Inputs | Typed requests, MIDI events and responses; ordered low words and frame epochs from TDM I/O. |
| Outputs | Scheduled packet fragments to TDM I/O. Valid addressed messages to local Session, MIDI Router, Serial MIDI or another typed endpoint. |

## First implementation

Frame registered, typed MIDI and control messages into each sender's scheduled auxiliary words. Validate source lease, destination, sequence, size, CRC and epoch before dispatch.

## Acceptance fixture

Golden word streams cover two simultaneous senders, invalid CRC, replayed sequence, restart and a targeted parameter edit observed by all boards. Only the addressed owner applies it.

## Related sequences

- [02 · APC plugged into Processing](../../../docs/firmware-atlas.html#apc-processing/sequence)
- [03 · DIN piano, sustain and Base synth](../../../docs/firmware-atlas.html#piano-sustain/sequence)
- [07 · Split and transpose MIDI to two outputs](../../../docs/firmware-atlas.html#midi-split/sequence)
- [13 · Run a stereo effect on Processing](../../../docs/firmware-atlas.html#remote-effect/sequence)
- [15 · Record a performance to microSD](../../../docs/firmware-atlas.html#record-to-sd/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/tdm_packets) · [All briefs](../../module-briefs.md)
