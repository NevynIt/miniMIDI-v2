Pico Debug Hub — Implementation task

1. Objective

Develop a headless, software-controlled debugging and programming hub for three independent Raspberry Pi Pico targets, using a fourth Raspberry Pi Pico (RP2040) as the debug probe.

The hub must support automated development, firmware deployment, debugging, serial monitoring and hardware testing without physical intervention during normal operation.

Use the official open-source Raspberry Pi Debug Probe firmware as the starting point:

https://github.com/raspberrypi/debugprobe

Reuse existing functionality wherever possible. Avoid unnecessary rewrites, dependencies and architectural complexity.

2. Functional architecture

The probe connects to the host computer through a single USB cable and exposes:

- 1 × standard CMSIS-DAP debugging interface.
- 1 × CDC serial control interface.
- 3 × independent CDC serial interfaces, one per target UART.

All three UART interfaces must operate simultaneously.

Only one target may be selected for SWD debugging and programming at any given time.

Target selection must be entirely software-controlled, without external multiplexers, switches or additional components.

Standard OpenOCD and GDB must remain compatible without modification.

3. Hardware architecture

Use dedicated GPIOs for each target.

The following is a proposed pin allocation, to be verified against the firmware and RP2040 hardware constraints before implementation.

Function| Target 1| Target 2| Target 3
SWCLK| GP2| GP6| GP10
SWDIO| GP3| GP7| GP11
UART TX| GP0| GP4| GP8
UART RX| GP1| GP5| GP9
RUN / Reset| GP12| GP13| GP14
UART implementation| UART0| UART1| PIO

All GPIO assignments refer to the probe.

Requirements:

- Common ground between probe and targets.
- 3.3 V logic.
- Independently powered targets.
- No unintended powering of unpowered targets through signal pins.
- Target RUN signals controlled using open-drain-style operation.
- Unselected SWD pins must remain in a high-impedance state.
- Switching targets must not interrupt their normal execution.

Keep the pin allocation centrally configurable.

4. SWD implementation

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

5. UART implementation

Provide three independent, bidirectional UART bridges.

Use:

- Hardware UART0.
- Hardware UART1.
- PIO-based UART for the third target.

Support independent baud rate configuration through USB CDC line coding.

Prioritize reliable operation at standard baud rates, particularly 115200 baud. Document any differences or limitations of the PIO UART.

UART traffic must remain independent of SWD target selection.

Implement appropriate buffering, overflow counters and non-blocking operation. Heavy UART traffic must not prevent probe control or debugging.

6. USB implementation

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

7. Control protocol

Implement a simple, documented, line-based ASCII protocol over the dedicated control CDC interface.

Minimum commands:

Command| Purpose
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

8. Probe self-programming and recovery

This is a critical requirement.

During development, assume that no additional debug probe is available to debug the Pico Debug Hub itself.

Implement a reliable mechanism for replacing the probe firmware directly through USB.

The "BOOTSEL" command must:

1. Validate that the requested operation is safe.
2. Acknowledge the command to the host.
3. Safely stop probe operations and release target signals.
4. Allow the acknowledgement to be transmitted.
5. Invoke the Pico SDK ROM USB bootloader reset function, such as "rom_reset_usb_boot(0, 0)".

The host must then be able to install a new UF2 firmware image and automatically reconnect to the probe after reboot.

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

9. Host-side CLI

Implement a lightweight Python CLI, suitable for both human operators and automated agents.

Example commands:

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

10. Testing strategy

Develop automated tests alongside the implementation.

Verify:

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

11. Deliverables

Produce:

- Complete firmware source code.
- Reproducible build configuration with pinned dependencies.
- Compiled ELF and UF2 firmware artifacts.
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

12. Implementation approach

Work incrementally, maintaining a usable firmware version at each milestone.

1. Establish and build the unmodified upstream firmware.
2. Add the control CDC interface, diagnostics and self-BOOTSEL functionality.
3. Implement and verify dynamic SWD target selection.
4. Add independent target reset control.
5. Add the three independent UART bridges.
6. Implement the host CLI and automated firmware update workflow.
7. Perform integration, stress and hardware-in-the-loop testing.
8. Complete documentation and release artifacts.

Implement the self-programming workflow early so it can be used throughout subsequent development.

Preserve known-good firmware artifacts at every milestone.

Raise architectural concerns, unexpected constraints and opportunities for simplification proactively.

Maintain a pragmatic engineering approach: reliability, simplicity, observability and testability take precedence over premature optimization.

Do not stop at an architectural proposal. Implement, build, test and document the solution, clearly identifying anything that cannot be physically verified.