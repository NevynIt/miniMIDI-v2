# Shared firmware contracts

The interface owner publishes the headers and conformance fixtures that modules build against. Each implementation consumes a pinned version of those inputs.

| First contract | Include in the handoff |
| --- | --- |
| [Public signal ports](../../labs/orchestration/GRAPH.md#read-the-ports) | Direction, signal type and compatible formats. Each Patchbay audio port carries one mono channel. A stereo source publishes separate L and R ports. MIDI event counts and associated controls are independent of port count. |
| MIDI events and ports | Board and port IDs, connection generations, time units, message representation, delivery and release semantics. |
| Session control | Typed owner addresses, intent IDs, domain revision, values and units, applied or rejected results, and projection lifetimes. |
| Runtime and resources | Execution context, queue ownership and capacity, buffer lifetime, lease validation, and fault handling. |
| Audio and board transport | Frame epoch, PCM and buffer layout, timed events, slot writer assignment, and the typed message registry with golden word streams. |

Start with the USB Device, Patchbay and Session handoff. Supply a host fixture that can drive a normalized input and report actual destinations. Check [disconnecting a matrix cable](../../labs/orchestration/GRAPH.md#change-a-cable-while-a-chord-rings) separately from retiring a physical device or explicitly silencing an instrument. Publish the exact types and fixture before the implementation assignments begin. Publish additional contracts as each scenario needs them.

[Module briefs](../module-briefs.md) · [Interface decisions](../../docs/firmware-research/07-module-interface-decisions.md)
