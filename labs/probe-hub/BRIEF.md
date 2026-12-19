# Pico Debug Hub — Implementation task

**[RP2350 target and planned 8 MiB PSRAM](../orchestration/rounds/TARGET.md)** · Keep the installed RP2040-Zero probe unchanged. The new application boards need independent identity and recovery checks once connected. Follow the [acoustic trial](../environment/BENCH.md#acoustic-trial) for R01.

> **Installed harness** · Use the [bench profile and current pin table](docs/wiring.md#long-edges-only) and [shared handback](../environment/BENCH.md). The original one-target setup and candidate pinout below are historical.

## 1. Objective

Develop a headless, software-controlled debugging and programming hub for three independent Raspberry Pi Pico targets. The probe is a **Waveshare RP2040-Zero**.

The hub must support automated development, firmware deployment, debugging, serial monitoring and hardware testing without physical intervention during normal operation.

The host's only hardware connection throughout development is USB to the Zero. There is no direct host access to a target, second probe, wire instrumentation or remote power control. One real Pico is already connected using standard debugprobe wiring. Preserve that connection and test it extensively. Jill will add two Picos after receiving a wiring guide matched to the firmware. See the [development prompt](PROMPT.md) for the opening design discussion.

Start with the official open-source [Raspberry Pi Debug Probe firmware](https://github.com/raspberrypi/debugprobe).

Reuse existing functionality wherever possible. Avoid unnecessary rewrites, dependencies and architectural complexity.

## 2. Functional architecture

The probe connects to the host computer through a single USB cable and exposes:

- 1 × standard CMSIS-DAP debugging interface.
- 1 × CDC serial control interface.
- 3 × independent CDC serial interfaces, one per target UART.

All three UART interfaces must operate simultaneously.

Only one target may be selected for SWD debugging and programming at any given time.

Target selection must be entirely software-controlled, without external multiplexers, switches or additional components.

Standard OpenOCD and GDB must remain compatible without modification.

## 3. Hardware architecture

Use dedicated GPIOs for each target. Preserve the existing Target 1 wiring. The [debugprobe v2.3.1 Pico configuration](https://github.com/raspberrypi/debugprobe/blob/debugprobe-v2.3.1/include/board_pico_config.h) gives the expected assignments. Check which connections are actually present, especially UART and the separate RUN lead. Leave unconfirmed lines released. A successful SWD reset alone cannot establish that RUN is wired.

**Candidate wiring for review.** Each GP number in the three target columns is a Zero GPIO label. The first column describes the other end at a [standard Pico](https://www.raspberrypi.com/documentation/microcontrollers/debug-probe.html#serial-connections). Confirm the map against the build before asking Jill to wire anything.

| Connection at the target | Target 1, existing | Target 2, later | Target 3, later |
| --- | --- | --- | --- |
| SWCLK on debug header | GP2 | GP6 | GP10 |
| SWDIO on debug header | GP3 | GP7 | GP11 |
| Pico RX GP1, pin 2 ← probe TX | GP4 | GP12 | GP8 |
| Pico TX GP0, pin 1 → probe RX | GP5 | GP13 | GP9 |
| [RUN, pin 30](https://datasheets.raspberrypi.com/pico/pico-datasheet.pdf#page=8) | GP1 if connected | GP26 | GP27 |
| GND | GND | GND | GND |
| UART on the probe | UART1 | UART0 | PIO |

These are [Zero edge pins](https://files.waveshare.com/upload/4/4c/RP2040_Zero.pdf). [RP2040 GPIO functions, table 2](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf#page=14) allow UART0 on GP12/13, leaving GP1 available for RUN. Remove competing UART stdio initialization and check startup, USB reconnect and diagnostics for accidental pin use. Keep GP15 free for the [USB enumeration workaround](https://github.com/raspberrypi/pico-sdk/blob/2.1.1/src/rp2_common/pico_fix/rp2040_usb_device_enumeration/rp2040_usb_device_enumeration.c) on affected silicon.

Use the [SDK board definition](https://github.com/raspberrypi/pico-sdk/blob/2.1.1/src/boards/include/boards/waveshare_rp2040_zero.h) with `PICO_BOARD=waveshare_rp2040_zero`. Adapt the [upstream CMake board check](https://github.com/raspberrypi/debugprobe/blob/debugprobe-v2.3.1/CMakeLists.txt) only in the working copy. Budget against [264 KiB SRAM and 2 MiB flash](https://www.waveshare.com/wiki/RP2040-Zero), including upstream's `copy_to_ram` code, stacks, heap, queues and UART buffers. Check USB DPRAM, PIO programs, state machines and DMA separately. Disable the Pico GP25 LED assumption. The Zero's GP16 WS2812B is optional local feedback. Evaluate its resource and timing cost under load and make every status available over USB.

### Electrical requirements

- Connect common ground first. Keep target power rails separate from the probe.
- 3.3 V logic.
- Independently powered targets.
- No unintended powering of unpowered targets through signal pins.
- Control target RUN by driving low or releasing the pin. Never drive it high.
- Unselected SWD pins must remain in a high-impedance state.
- Switching targets must not interrupt their normal execution.

Keep the pin allocation centrally configurable.

Review pull resistors, idle UART TX, output enables and pad defaults during reset, startup, selection, disconnect, watchdog restart and ROM boot. Use schematics, datasheets, code and register observations to identify risks. USB can establish functional behavior and report configured pin state. It cannot prove that a line stayed electrically high impedance, that no glitch occurred or that no current entered an unpowered target. If safe operation conflicts with the wiring constraints, show the evidence and leave the operating policy to Jill. Do not test by driving a known unpowered board.

## 4. SWD implementation

Adapt the existing PIO-based SWD implementation to support dynamic GPIO reassignment.

Prefer reusing the existing SWD PIO resources rather than duplicating the implementation for every target.

Review all CMSIS-DAP operations for compatibility with dynamic target selection, including reset, clock configuration, pin manipulation and SWD sequences.

Implement safe switching:

- Default to no selected target after probe startup.
- Reject SWD operations when no target is selected.
- Prevent target changes during active debug sessions.
- Properly stop and reinitialize the SWD state machine when switching.
- Release the previous target's pins before enabling the new ones.
- Handle stale debug sessions and disconnected host applications.
- Provide an explicit forced-release operation for recovery.

Ensure that programming or resetting one target cannot affect another.

## 5. UART implementation

Provide three independent, bidirectional UART bridges.

Use:

- Hardware UART0.
- Hardware UART1.
- PIO-based UART for the third target.

Support independent baud rate configuration through USB CDC line coding.

Prioritize reliable operation at standard baud rates, particularly 115200 baud. Document any differences or limitations of the PIO UART.

UART traffic must remain independent of SWD target selection.

Implement appropriate buffering, overflow counters and non-blocking operation. Heavy UART traffic must not prevent probe control or debugging.

## 6. USB implementation

Extend the existing TinyUSB implementation.

Expose clearly identifiable interfaces:

- CMSIS-DAP
- Probe Control
- Target 1 UART
- Target 2 UART
- Target 3 UART

Provide a stable, unique USB device serial number.

Verify USB endpoint allocation, DPRAM consumption, descriptors, interface associations and host compatibility.

Host software must discover interfaces reliably rather than assuming fixed serial port numbers.

## 7. Control protocol

Implement a simple, documented, line-based ASCII protocol over the dedicated control CDC interface.

Minimum commands:

Command| Purpose
---|---
"HELP"| List supported commands
"INFO"| Probe identity and capabilities
"VERSION"| Firmware version and build identifier
"STATUS"| Selected target and debug session state
"SELECT 1"| Select target 1 for SWD
"SELECT 2"| Select target 2 for SWD
"SELECT 3"| Select target 3 for SWD
"DESELECT"| Release the selected target
"RESET 1"| Reset target 1
"RESET 2"| Reset target 2
"RESET 3"| Reset target 3
"RELEASE FORCE"| Recover from a stale debug session
"DIAG"| Retrieve internal probe diagnostics
"SELFTEST"| Run non-destructive probe self-tests
"REBOOT"| Restart the probe itself
"BOOTSEL"| Restart the probe into its ROM USB bootloader

Use consistent machine-readable responses, explicit error codes and bounded response times.

Keep unsolicited logging separate from command responses.

The control interface must remain responsive regardless of target state or activity.

## 8. Probe self-programming and recovery

This is a critical requirement.

Distinguish first installation from subsequent updates. Identify the installed probe firmware and its available USB reset paths. Do not assume it understands the hub's new commands. If it cannot enter ROM over USB, coordinate a one-time physical BOOTSEL entry with Jill. Keep a restorable known-good image and instructions before replacing firmware.

Implement a reliable mechanism for replacing the probe firmware directly through USB.

The "BOOTSEL" command must:

1. Validate that the requested operation is safe.
2. Acknowledge the command to the host.
3. Safely stop probe operations and release target signals.
4. Allow the acknowledgement to be transmitted.
5. Invoke the Pico SDK ROM USB bootloader reset function, such as "rom_reset_usb_boot(0, 0)".

The host must then be able to install a new UF2 firmware image and automatically reconnect to the probe after reboot. Test a direct USB path with `picotool` since the [lab environment](../environment/USB.md) does not expose mass-storage block devices. Correlate the assigned USB port with device identity across re-enumeration. Refuse ambiguous writes and verify the returning probe serial and expected build.

Support automated installation of different firmware versions, including previous known-good versions.

Provide the following additional development and diagnostic capabilities:

- Firmware version and Git commit identification.
- Internal diagnostic counters.
- Startup diagnostics.
- USB, UART, PIO and SWD resource status.
- Watchdog supervision.
- Reset reason reporting where available.
- Internal diagnostic log retrieval.
- Optional diagnostic firmware builds with increased logging.

Keep the physical BOOTSEL recovery mechanism intact.

Investigate the SDK's standard USB reset support as an additional software recovery path if it can be integrated cleanly.

Explicitly document that software-triggered recovery cannot be guaranteed if the firmware completely crashes or USB communication becomes unavailable.

Do not claim full headless recovery from arbitrary firmware failures unless demonstrated.

## 9. Host-side CLI

Implement a lightweight Python CLI, suitable for both human operators and automated agents.

Example commands:

```sh
probe list
probe info
probe status
probe select 2
probe flash 2 firmware.elf
probe debug 2
probe reset 3
probe monitor 1
probe deselect
probe diagnostics
probe selftest
probe reboot
probe bootsel
probe update probe-firmware.uf2
```

The CLI must:

- Discover the probe and its interfaces automatically.
- Support explicit probe identification if multiple hubs are connected.
- Use standard OpenOCD for target programming and debugging.
- Prevent concurrent operations from selecting different targets.
- Return meaningful exit codes.
- Support configurable timeouts.
- Handle USB disconnects and reconnections.
- Support automated probe firmware upgrades and downgrades.
- Identify the intended bootloader device before installing firmware.
- Verify the reported firmware version after installation.
- Never silently flash an unidentified device.

Prioritize Linux for automated development, while keeping the implementation portable where practical.

## 10. Testing strategy

Develop automated tests alongside the implementation.

**Offline.** Exercise the real protocol, selection, queue and update code with simulated hardware and USB discovery. Inject missing or unresponsive targets, power loss, stale DAP packets, competing clients and ambiguous bootloaders. Deliberately swap two mappings in a test double to check that the tests detect a wrong target. Model failures that would strand the only probe here.

**One real target now.** Once exclusively assigned, record the installed probe's behavior first. Use the Zero's USB connection for all tests. Load a small test program over SWD that reports target identity, firmware build, boot marker, heartbeat and numbered checksummed replies. Read its state through SWD and use UART when wired. Repeat flash and readback verification, GDB halt, break, step and resume, reset, interrupted OpenOCD, forced release and reconnection. Exercise empty slots without disturbing Target 1. Run sustained bidirectional UART traffic at 115200 baud, vary line coding, stall the reader and measure control responsiveness. Where UART is wired, try the PIO bridge on the same pair in a separate test build. Distinguish RUN reset from software reset, and intentional target pauses from lost data. Exercise safe probe updates and rollback early.

**Two more targets later.** Complete all independent development while waiting. Give Jill an exact wiring diagram for the tested build, including both ends, grounds and power assumptions. After connection, identify each Pico individually before writing. Run the same suite on each. Drive three distinct bidirectional streams concurrently while programming or debugging one Pico. Rotate roles. Interrupt a session with queued work, recover, switch and check for stale operations. Check the other two Picos' boot markers, heartbeats, streams and flash contents for unintended changes.

State the load, run length and response budget before each stress run. Report repetitions, byte counts, losses, corruption, per-port overflow counts, p99 and maximum control latency, timeouts and recovery outcomes. Correlate host timestamps and OpenOCD/GDB results with target output and probe diagnostics over USB. Separate offline results, one-target observations, three-target observations and properties outside USB visibility. An absent target is a different case from a connected, unpowered one.

### Coverage

- USB enumeration of all five logical interfaces.
- Independent programming of all three targets.
- Flash verification.
- GDB debugging and breakpoints on every target.
- Independent target resets.
- Repeated target switching.
- Simultaneous bidirectional UART traffic.
- UART operation during SWD programming.
- Control interface responsiveness under load.
- Disconnected, unpowered and unresponsive targets.
- Recovery from interrupted OpenOCD sessions.
- No unintended reset or programming of other targets.
- Probe reboot and software-triggered BOOTSEL.
- Automated firmware upgrade and downgrade.
- Reinstallation of a known-good probe firmware.
- Recovery from interrupted or unsuccessful firmware updates where possible.

Provide repeatable hardware-in-the-loop tests that can be executed unattended.

Separate hardware-independent tests from tests requiring physical equipment.

Never report unexecuted hardware tests as passing.

## 11. Deliverables

Produce:

- Complete firmware source code.
- Reproducible build configuration with pinned dependencies.
- Compiled ELF and UF2 firmware artifacts clearly labelled for the Waveshare RP2040-Zero, separate from the stock-board lab demos.
- Python host CLI.
- Automated test suite.
- Hardware connection diagram and pinout.
- Firmware architecture diagram.
- Control protocol specification.
- Installation and operating instructions.
- Development and recovery instructions.
- Resource utilization report.
- Known limitations, risk register and technical debt register.

Preserve upstream licensing and attribution.

## 12. Implementation approach

Work incrementally, maintaining a usable firmware version at each milestone.

1. Establish the unmodified upstream Pico build offline and add a separate Zero build in the lab.
2. Add the control CDC interface, diagnostics, self-BOOTSEL and the minimum host update and rollback path.
3. Implement and verify dynamic SWD target selection.
4. Add independent target reset control.
5. Add the three independent UART bridges.
6. Complete the host CLI and automated firmware update workflow.
7. Extend ongoing one-target integration and stress testing to three real Picos as soon as connected.
8. Complete documentation and release artifacts.

Implement the self-programming workflow early so it can be used throughout subsequent development.

Preserve known-good firmware artifacts at every milestone.

Raise architectural concerns, unexpected constraints and opportunities for simplification proactively.

Maintain a pragmatic engineering approach: reliability, simplicity, observability and testability take precedence over premature optimization.

Do not stop at an architectural proposal. Implement, build, test and document the solution, clearly identifying anything that cannot be physically verified.

## 13. Physical UART, diagnostics and visual verification · port 8113

Extend the [current bench](docs/bench-build.md) and [commissioning record](docs/commissioning.md). Verify each physical TX/RX pair against an identified, powered target in both directions. Distinguish internal loopback from wired evidence. Run simultaneous sequence and checksum traffic, report loss, latency and overflow per target, and check peer isolation through an authorized SWD halt, reset or reconnect. Record fixture versions and restore the agreed bench state.

Take over the [diagnostics brief](../diagnostics/BRIEF.md). Correlate boot and runtime records with target identity, timestamps and run IDs. Cover filtering, bounded capture, slow or failed sinks, drops and recovery. Keep time-sensitive UART and debug paths responsive. [Stack Boot](../stack-boot/BRIEF.md) decides when to arm or recover a stack.

Use the optional [read-only webcam](../environment/WEBCAM.md) to compare a visible run ID, display pattern or LED sequence with UART reports. Mark absent, obscured or stale frames inconclusive. Record expected and observed behavior separately. Images cannot prove electrical state or precise timing. Keep raw frames private. The host operator owns capture. Leave all programming, reset, serial control and camera controls off HTTP.
