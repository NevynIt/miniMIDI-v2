# Support both RP2040 and RP2350 as application targets

The [shared hardware plan](../../../orchestration/rounds/TARGET.md) uses the RP2040 rig as a measurement baseline. Jill also wants musicians to be able to build a fully functional miniMIDI rig with RP2040 boards. Design and verify audio buffering, synchronization, physical TDM and messaging on both families, with separate capacity and timing budgets.

The RP2040 has 264 KiB of internal SRAM and the RP2350 has 520 KiB. Keep a working path on each without external RAM. Treat the planned 8 MiB PSRAM and each board’s local SD storage as separate resources. The [bench](../../../environment/BENCH.md#board-and-peripheral-map) has a reader on A, while a [Processing board](../../../../hardware/processing/START_HERE.md#assembly-files) can have its own.

Boards of both families can participate in one stack. Use a common wire protocol, timing model and programming interface. Each board reports its capabilities and limits. An RP2040 can lead the stack while an RP2350 runs an instrument or effect.
