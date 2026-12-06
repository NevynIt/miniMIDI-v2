# Runtime

**Owned state.** Service schedule, execution budgets and watchdog progress.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/runtime/` |
| Placement | Base / Processing · cores 0 + 1 |
| Control | `registerService(hook, budget), start(), requestStop()` |
| Inputs | Monotonic time, IRQ/DMA readiness, service and render heartbeats. |
| Outputs | Calls registered service and render hooks within budgets; reports health to Boot; refreshes watchdog on progress. |

## First implementation

Provide a bounded foreground loop and the render wakeup boundary on RP2350. Pass work through registered hooks with an explicit execution context.

## Acceptance fixture

A simulated clock demonstrates bounded foreground progress during MIDI bursts, one render wakeup per block, detectable missed render and a stopped lease only after both relevant contexts are quiet.

## Related sequences

- [08 · Boot safely and discover a stack](../../../docs/firmware-atlas.html#cold-boot/sequence)
- [11 · Save and recover after interrupted flash](../../../docs/firmware-atlas.html#save-recovery/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/runtime) · [All briefs](../../module-briefs.md)
