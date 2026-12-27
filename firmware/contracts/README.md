# Shared firmware contracts

**Current architecture:** [module execution and timing](../architecture/08-module-execution-and-timing.md) and [binary package plan](../inventory/07-binary-module-plan.md). The exact binary headers are not frozen. Older handoffs below remain useful fixtures; the current specification governs new interfaces.

The interface owner publishes the headers and conformance fixtures that modules build against. Each implementation consumes a pinned version of those inputs.

| First contract | Include in the handoff |
| --- | --- |
| [Public signal ports](../../labs/orchestration/GRAPH.md#read-the-ports) | Direction, signal type and compatible formats. Each Patchbay audio port carries one mono channel. A stereo source publishes separate L and R ports. MIDI event counts and associated controls are independent of port count. |
| Communication streams | Ordered MIDI delivery windows, no mandatory per-event timestamp; distinct generic byte RX/TX streams; endpoint IDs, generation, capacity and release/framing semantics. |
| Session control | Typed owner addresses, intent IDs, domain revision, values and units, applied or rejected results, and projection lifetimes. |
| Runtime and resources | Per Block (32 frames), RR and Callable entry contracts; core ownership, inclusive execution bounds, ready-window lifetime, bounded request/completion and fault handling. |
| Timing and bindings | Per-core budgets, service/IRQ allowances, SRAM-only PB closure, immutable vs mutable RAM bindings, coherent block publication, timing evidence and qualification. |
| Audio and board transport | Frame epoch, PCM and buffer layout, timed events, slot writer assignment, and the typed message registry with golden word streams. |

Start with the minimal runtime/loader/clock/arena/scheduler, bounded callable and communication-stream contracts, virtual HAL and representative Processing, Library, Interaction and RR service slice. Use the existing USB Device, Patchbay and Session handoff as integration evidence. Supply a host fixture that can drive a normalized input and report actual destinations. Check [disconnecting a matrix cable](../../labs/orchestration/GRAPH.md#change-a-cable-while-a-chord-rings) separately from retiring a physical device or explicitly silencing an instrument. Publish the exact types and fixture before the implementation assignments begin. Publish additional contracts as each scenario needs them.

[Module briefs](../module-briefs.md) · [Interface decisions](../../docs/firmware-research/07-module-interface-decisions.md)
