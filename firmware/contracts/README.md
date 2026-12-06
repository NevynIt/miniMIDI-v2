# Shared firmware contracts

The interface owner publishes the headers and conformance fixtures that modules build against. Each implementation consumes a pinned version of those inputs.

| First contract | Include in the handoff |
| --- | --- |
| MIDI events and ports | Board and port IDs, connection generations, time units, message representation, delivery and release semantics. |
| Session control | Typed owner addresses, intent IDs, domain revision, values and units, applied or rejected results, and projection lifetimes. |
| Runtime and resources | Execution context, queue ownership and capacity, buffer lifetime, lease validation, and fault handling. |
| Audio and board transport | Frame epoch, PCM and buffer layout, timed events, slot writer assignment, and the typed message registry with golden word streams. |

Start with the USB Device, MIDI Router and Session handoff. Supply a host fixture that can drive a normalized input, report the destination and exercise disconnect and scoped release. Publish the exact types and fixture before the implementation assignments begin. Publish additional contracts as each scenario needs them.

[Module briefs](../module-briefs.md) · [Interface decisions](../../docs/firmware-research/07-module-interface-decisions.md)
