# Serial MIDI

**Owned state.** UART/PIO parser state, running status and transmit FIFO per serial port.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/serial_midi/` |
| Placement | TRS MIDI · firmware target |
| Control | `configure(uartLease), service(), sendMidi(endpoint, event)` |
| Inputs | Serial bytes from local optocouplers and UART/PIO; typed output events addressed to a local port. |
| Outputs | Normalized input events with board and port identity to local TDM Packets; encoded bytes to local serial output drivers. |

## First implementation

Implement independent MIDI 1.0 parsers and transmit queues for TRS MIDI. Start with one hardware UART pair using native USB for the standalone fixture. Add PIO-backed ports and stacked TDM through the verified resource profile.

## Acceptance fixture

Replay running status with realtime bytes interleaved, plus sustain and release on a second port. Verify correct port IDs and byte order, bounded transmit backpressure, and a valid DIN-to-Type-A bench path.

## Related sequences

- [03 · DIN piano, sustain and Base synth](../../../docs/firmware-atlas.html#piano-sustain/sequence)
- [07 · Split and transpose MIDI to two outputs](../../../docs/firmware-atlas.html#midi-split/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/serial_midi) · [All briefs](../../module-briefs.md)
