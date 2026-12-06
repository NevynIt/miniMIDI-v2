# Pixel Output

**Owned state.** GPIO/PIO/DMA lease, pending frame and brightness limit per sink.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/pixels/` |
| Placement | Base / Processing · per strip or matrix |
| Control | `configure(pinLease, geometry, powerLimit), submitFrame(frame)` |
| Inputs | PixelFrame from a renderer; DMA completion from its PIO/DMA path. |
| Outputs | Addressable LED waveform and completion counters. New display frames can supersede old ones. |

## First implementation

Accept frames for an LED matrix or strip through a configured GPIO/PIO/DMA lease. Apply the per-output brightness ceiling before producing the waveform.

## Acceptance fixture

Drive two fixtures with different GPIOs, lengths and pixel orders. Verify independent output and bounded queueing. Coalescing an old frame leaves the other instance and audio progress unaffected.

## Related sequences

- [04 · Two independent key-light views](../../../docs/firmware-atlas.html#key-lights/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/pixels) · [All briefs](../../module-briefs.md)
