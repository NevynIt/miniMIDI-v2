# Hardware target for every miniMIDI round

Design for **RP2350 with 8 MiB external PSRAM**. Jill connected a [separate headerless RP2350](../../environment/BENCH.md) over USB on 20 December. R33 covers measurements with internal memory. The expanded profile remains a design target until measured on fitted hardware. The connected YDs and debug Zero remain RP2040s. Keep both board builds and the existing harness working. A limit found on a YD is a baseline to investigate on RP2350.

| Profile | Use |
|---|---|
| RP2350, 520 KiB internal SRAM, nominal 150 MHz | Primary application build and performance budget. Start with the Arm Cortex-M33 build. Track actual system clock, target ISA and ABI. Keep an internal-memory-only path for stock Pico 2. |
| RP2350 plus planned 8 MiB PSRAM | Main expanded configuration. Model the extra bank today. Verify board, chip select, memory part, timing, usable capacity and linker reservations before claiming hardware results. |
| RP2040, 264 KiB internal SRAM | Current physical proof for transport, peripherals and reduced workloads. Do not copy its pinout, programmer or measured deadlines onto new boards without qualification. The existing Zero probe keeps its own profile. |

[RP2350 specifications](https://datasheets.raspberrypi.com/rp2350/rp2350-datasheet.pdf#page=14) · [RP2040 specifications](https://www.raspberrypi.com/products/rp2040/specifications/) · [miniMIDI board profiles and BOMs](../../../docs/firmware-research/05-hardware-and-processing-nodes.md)

For firmware, simulation and browser planning, show which profile the results describe. Track internal SRAM, PSRAM, flash and SD independently. Keep active state, critical code and imminent audio blocks in internal memory first. Try external memory for samples, delay history, caches, captures and staging. Compare worst render time and contention under simultaneous flash, PSRAM and SD activity. Report performance, capacity and graceful reductions when external memory is absent.

Use target builds, link maps, portable tests and explicitly labelled simulations while hardware is pending. Re-run relevant stress cases when the new boards are connected and assigned. Identify real measurements separately from simulated results. Browser-only modules can use the profile for simulated peers without taking a firmware dependency.
