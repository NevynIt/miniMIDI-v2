# Probe Hub design review

Design interview and source review for the [implementation brief](../BRIEF.md). No build or bench results are implied. See the [glossary](../GLOSSARY.md) for the distinction between a slot and a target.

## Agreed bench conditions

- Jill assigned the Zero and Target 1 exclusively to this lab for the planned firmware tests. Access is through the Zero's USB connection only. This records the scope of this handoff, without granting future sessions standing access.
- Only the debug header connection is confirmed for Target 1. Preserve Zero GP2 to SWCLK, GP3 to SWDIO and ground. No RUN wire is connected. Keep GP1 and the unconfirmed UART leads GP4/5 released. The additional targets will be connected later.
- The same PC powers both boards separately. All wired boards will stay powered. Use direct wires, common ground and separate power rails. Simulate loss of target power. No test may drive a known unpowered board.
- Both installed images and user data may be overwritten. No original-state restoration is required at handback. Still establish the installed baseline, retain a usable rollback image and preserve known-good milestone builds.
- Coordinate physical BOOTSEL with Jill if needed for first installation. Wait until the offline checks and the recovery path are ready. Keep physical BOOTSEL available for later recovery.

## Agreed host behavior

- The CLI supervises unmodified OpenOCD and GDB for automation. Manual use needs exclusive ownership. A silent debugger keeps its session. Block reassignment until the old client and its outstanding work are excluded.
- After observing the transition on the uniquely matched assigned port, the updater may run the volatile flash ID helper there. Ambiguous routing permits no device writes. Require a matching flash ID before erasing or programming. A lost transition cannot authorize an automatic retry.
- Expect fixed target wiring after setup. Routine headless use should require no operator confirmation. Identify each target at commissioning, automatically check available IDs during programming and reject contradictory evidence. Avoid extra halts during routine selection.

## Identifying and resetting a target over the debug header

The [RP2040 board ID](https://github.com/raspberrypi/pico-sdk/blob/2.1.1/src/rp2_common/pico_unique_id/include/pico/unique_id.h#L21-L35) comes from the attached flash chip. Two Picos can share the same SWD identification registers and flash model. [Reading a fresh flash ID](https://github.com/raspberrypi/pico-sdk/blob/2.1.1/src/rp2_common/hardware_flash/include/hardware/flash.h#L85-L114) interrupts execution from flash, so a good time to read it is when both cores are already stopped to program that slot. Test firmware can also expose its cached ID in SRAM alongside the boot marker and heartbeat.

The [previous bench measurements](../../usb-descriptors/docs/measurements.md) document a case where an OpenOCD core reset left both cores waiting on a spinlock. Compare a whole-chip watchdog reset over SWD with the usual core reset and check that both cores return. The [SDK watchdog implementation](https://github.com/raspberrypi/pico-sdk/blob/2.1.1/src/rp2_common/hardware_watchdog/watchdog.c) clears the alternate boot marker and selects the reset domains. This still requires access to the target over SWD.

## What survives a host interruption?

| Interruption | What can outlive the client | Test that distinguishes safe recovery |
|---|---|---|
| OpenOCD stops between requests | Armed USB transfers, queued requests and replies, a partially received command group, an executing transfer and the PIO FIFO | Pause each stage on slot 1, force release and select slot 2. Inject late completions and check both the physical slot chosen by the test double and the reply seen by the new client. |
| The CLI exits while OpenOCD lives | A process able to send fresh packets for its old target | Keep the old client sending, try to select slot 2 and verify that no old work reaches it. Also pause a healthy debugger at a breakpoint. Silence alone cannot distinguish the two cases. |
| The updater exits after BOOTSEL | A ROM device with a new USB address, potentially alongside another RP2040 | Change addresses, reuse an address on another path and swap the device between discovery and write. Count RAM operations separately from flash erase and program operations. |
| A write stops partway through | A possibly incomplete image on the original probe | Check the interrupted probe's identity again before recovery. Reject a different probe even if it is now the sole visible device. |

The [v2.3.1 endpoint handler](https://github.com/raspberrypi/debugprobe/blob/debugprobe-v2.3.1/src/tusb_edpt_handler.c#L112-L277) arms USB OUT before dispatch and defers queued groups. [CMSIS-DAP Connect](https://github.com/raspberrypi/debugprobe/blob/debugprobe-v2.3.1/CMSIS_DAP/CMSIS/DAP/Firmware/Source/DAP.c#L202-L244) selects a debug protocol. It carries no hub slot or client identity. [PIO writes](https://github.com/raspberrypi/debugprobe/blob/debugprobe-v2.3.1/src/probe.c#L107-L149) can still be in flight after the call returns.

## First installation and recovery

The [stock descriptors](https://github.com/raspberrypi/debugprobe/blob/debugprobe-v2.3.1/src/usb_descriptors.c#L49-L116) match the cached probe product, USB IDs and device revision. That establishes neither the exact installed bytes nor an exclusive assignment. The [stock CDC handler](https://github.com/raspberrypi/debugprobe/blob/debugprobe-v2.3.1/src/cdc_uart.c#L222-L242) treats 1200 baud as UART configuration. There is no SDK reset interface in those descriptors. The Zero's [BOOT and RESET buttons](https://www.waveshare.com/wiki/RP2040-Zero) allow ROM entry while USB stays connected.

The running [debugprobe serial](https://github.com/raspberrypi/debugprobe/blob/debugprobe-v2.3.1/src/get_serial.c#L37-L50) comes from flash. The [ROM serial](https://github.com/raspberrypi/pico-bootrom-rp2040/blob/master/bootrom/usb_boot_device.c#L392-L400) comes from revision numbers that multiple boards can share. Even [picotool 2.1.1's flash ID check](https://github.com/raspberrypi/picotool/blob/2.1.1/picoboot_connection/picoboot_connection.c#L622-L682) writes and executes a 152-byte helper in volatile memory. Scanning unidentified bootloaders with that check has side effects.

One experiment for normal updates is to leave a fresh per-update value in reserved SRAM before entering BOOTSEL and read it back before loading a helper. The [ROM boot sequence](https://github.com/raspberrypi/pico-bootrom-rp2040/blob/master/bootrom/bootrom_main.c#L167-L201) clears USB DPRAM and [PICOBOOT can read SRAM](https://github.com/raspberrypi/pico-bootrom-rp2040/blob/master/bootrom/async_task.c#L156-L198). Retention at a chosen address still needs testing. This would give no such evidence on first installation, after a power cycle or when the host loses its record of the update.

The [earlier bench helper](../../usb-descriptors/host/deploy.py) uses a separate target USB connection. This lab has only the probe's USB link. The [Studio project storage layout](../../usb-descriptors/studio/CONTRACT.md) illustrates why a firmware UF2 may omit user data.

## Direct wiring risks

The [Zero schematic](https://files.waveshare.com/upload/4/4c/RP2040_Zero.pdf) exposes the candidate pins and connects the RGB LED to GP16. The [SDK board definition](https://github.com/raspberrypi/pico-sdk/blob/2.1.1/src/boards/include/boards/waveshare_rp2040_zero.h) defaults to UART0 on GP0/1. [Upstream startup](https://github.com/raspberrypi/debugprobe/blob/debugprobe-v2.3.1/src/main.c) calls both board initialization and UART stdio. This overlaps the candidate GP1 RUN lead. The [SDK enumeration workaround](https://github.com/raspberrypi/pico-sdk/blob/2.1.1/src/rp2_common/pico_fix/rp2040_usb_device_enumeration/rp2040_usb_device_enumeration.c) temporarily uses GP15 on affected chips.

The [Pico datasheet, section 2.1](https://datasheets.raspberrypi.com/pico/pico-datasheet.pdf#page=8) describes the weak pull-up on RUN. The [RP2040 datasheet, sections 5.5.1–5.5.3](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf) lists reset pull-downs on GP1, GP26 and GP27. With just two equal opposing pulls, the estimated voltage is 1.65 V on a 3.3 V system, below the specified 2 V digital high threshold. This illustrates a risk during reset or ROM entry, even with both boards powered. Application code cannot remove the pull before it runs. The estimate is not a measurement.

GP26 and GP27 are also ADC-capable pads without the fault-tolerant designation of GP1. Review both directions of current flow, including a powered target's RUN pull-up or idle UART TX when the probe loses power. USB can report configured pad state and evidence of a restart, but it cannot show leakage current or rule out a short glitch.

## Agreed recovery behavior

- Use SWD reset by default. Keep optional RUN disconnected in the direct-wire guide. If a debug session occupies SWD, report busy instead of switching targets.
- Forced release ends in no selection. Do not send resume or reset to the old target. It could be halted halfway through programming.
- An explicit, scriptable recovery can reinstall a known-good build after interrupted self-update. Re-establish the saved physical port and unique flash identity before writing. Leave other bootloaders alone.
