# TDM I/O

**Owned state.** PIO/DMA stream state, frame count and physical writer mask.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/audio_tdm/` |
| Placement | Base clock owner / CPU board followers |
| Control | `configure(slotPlan), startClockOrFollow(), armAt(epoch, frame), stopSafe()` |
| Inputs | PCM blocks, scheduled message words, global BCLK/FS and DMA completions. |
| Outputs | Frame-tagged PCM to Audio Graph, message words to TDM Packets and timed bus output. Enforces high impedance outside owned windows. |

## First implementation

Implement the physical 48 kHz frame, codec PCM adapter and CPU lane/slot lease in PIO/DMA. Start with one writer per lane and a high-impedance fallback.

## Acceptance fixture

Capture separate PCM16 and message halves on a logic analyzer. Verify frame alignment under DMA load and safe output disable during reset, clock loss or starvation before testing guarded shared-lane handoff.

## Related sequences

- [03 · DIN piano, sustain and Base synth](../../../docs/firmware-atlas.html#piano-sustain/sequence)
- [08 · Boot safely and discover a stack](../../../docs/firmware-atlas.html#cold-boot/sequence)
- [10 · Apply a patch while a key is held](../../../docs/firmware-atlas.html#apply-patch/sequence)
- [13 · Run a stereo effect on Processing](../../../docs/firmware-atlas.html#remote-effect/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/audio_tdm) · [All briefs](../../module-briefs.md)
