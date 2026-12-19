# Write two slots ahead for Switchback

**Measured on three YD-RP2040s, 19 December 2026.** Use +2 by default for the fixed [R02 route](../results/README.md). Keep +1 and +3 available. Both processing boards use the same setting in this fixture. A later patch may choose locally.

During wire slot 100, read completed input 99 and write output 102. The active input remains the [blind spot](0011-keep-wire-slot-numbers.md#one-slot-in-flight). No track resize, runtime negotiation, extra MIDI queue or automatic path compensation is needed. A’s Note On is associated with its actual wire slot. B consumes the completed batch once. C measures the echo tap 12,000 samples back from its input.

+1 worked under the normal load. Extending one B job in 120 to 860 µs repeatedly missed the +1 deadline. The three +2 takes with the same workload kept every sample. +3 added another 64 frames over the two processing steps with no additional benefit in this experiment.

A late B job advances the instrument. The transport leaves an already due DMA slot alone. Both listeners reject the old sequence number and use zero for that B input. A missed send does not shift later notes. C can still play a delayed tap from earlier history. This rule reproduces a measured failure and keeps the timeline intact. It does not settle the musical choice between silence, holding or rescheduling for other patches.

A mix of B’s direct dry lane with C’s return can use a 96-frame offset at +2. C’s bypass is already aligned with the direct component of its own mix. [Alignment is optional](0003-selectable-latency-compensation.md). Measuring a fixed lead costs no per-call prediction of processor duration.

Keep [both targets](0001-support-both-picos.md) functional with internal SRAM. The RP2350 hardware, PSRAM, long-running drift and concurrent SD load have no measurements from this round.
