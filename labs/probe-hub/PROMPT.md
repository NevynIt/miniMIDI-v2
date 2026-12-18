# Pico Debug Hub development prompt

$grill-with-docs — Start with a design interview before implementation. Read the root, shared and lab-specific AGENTS files, the lab index and the full `labs/probe-hub/BRIEF.md`. If the skill is missing from the picker, read `/home/agent/.agents/skills/grill-with-docs/SKILL.md` and follow its `grilling` and `domain-modeling` instructions.

Check the source and board documentation first. Ask the independent questions that are ready in each round, give a recommendation for each and wait for my answers. Resolve any unknowns about the existing wiring, what firmware must be preserved, exclusive bench assignment and first installation. Record agreed terminology in the lab glossary as it emerges. Offer a decision record only for consequential trade-offs. Confirm our shared understanding before building.

Then implement, build, test and document the full brief on `labs/probe-hub`. Prototype every choice an experiment can settle, compare alternatives under the same conditions, recommend one from the observations and implement it. Leave product and preference choices to me.

**Can work meant for one board ever reach another when the host disappears midway through an operation?** Test this across both target selection and probe updates.

## The bench

The probe is a **Waveshare RP2040-Zero**. Its USB port is your only hardware access throughout development. There is no target USB, second probe, scope, logic analyzer, meter or remotely controlled power switch. No test can depend on someone watching an LED or measuring wires. Build and test offline first. Use only the exclusively assigned hardware.

Preserve the existing Pico as Target 1. Start from the [upstream pin assignments](https://github.com/raspberrypi/debugprobe/blob/debugprobe-v2.3.1/include/board_pico_config.h). Expect GP2/3 for SWCLK/SWDIO and GP4/5 for UART1 TX/RX. Confirm which leads exist, especially GP1 to RUN. Keep unknown lines released. For Targets 2 and 3, evaluate GP6/7 and GP10/11 for SWD, GP12/13 UART0 and GP8/9 PIO for TX/RX, and GP26 and GP27 for RUN respectively. All numbers refer to the Zero. Give me the build-matched wiring guide before I connect the other boards.

Build the unmodified `/reference/debugprobe` v2.3.1 Pico baseline offline. Add a separate `waveshare_rp2040_zero` build in the lab. Check [edge pins and the GP16 RGB LED](https://files.waveshare.com/upload/4/4c/RP2040_Zero.pdf), UART stdio conflicts, [264 KiB SRAM and 2 MiB flash](https://www.waveshare.com/wiki/RP2040-Zero), code copied to RAM, stack margins, USB endpoints and DPRAM, PIO and DMA. Evaluate optional LED feedback under load. Keep diagnostics accessible over USB.

## One real Pico now

Establish the installed baseline and recovery path before replacing firmware. Implement USB self-update early. Distinguish any one-time manual BOOTSEL entry from normal updates. Try `picotool` over USB without a mounted drive. Check acknowledgement, configured pin release, ROM device identification, UF2 installation, returning serial and expected build. Exercise upgrade, downgrade and known-good restoration. Simulate interrupted writes and a second bootloader. Require zero writes on ambiguous identity.

Test extensively on the attached Pico. Use SWD-loaded test firmware with identity, boot markers, heartbeats and numbered, checksummed replies. Read state over SWD even if only the debug header is wired. Repeat flash and readback, GDB breakpoints, step and resume, resets, competing clients, interrupted OpenOCD, forced release, empty-slot selection and reconnects. If UART is connected, run sustained 115200-baud traffic in both directions. Try the PIO UART on that pair in a separate test build. Keep developing and testing the full three-target implementation offline.

## Three real Picos after I wire them

Identify each board before flashing. Run three simultaneous bidirectional 115200-baud streams. Program, debug and reset one target while checking the other two for unexpected restarts, halts, data loss or flash changes. Rotate roles. Interrupt queued DAP work, recover with `RELEASE FORCE`, switch targets and check for stale commands. Test stalled readers and unresponsive targets.

Report loads, durations, repetitions, per-port errors, overflow counts, p99 and maximum control latency, timeouts and recovery outcomes. Separate simulated results, one-board and three-board observations, and electrical properties that USB cannot verify. Review back-power risk, idle TX, pulls and pin release from schematics and firmware. Escalate any conflict between safe operation and wiring constraints with evidence.

Preserve licensing, known-good images, physical BOOTSEL, stock OpenOCD/GDB and CLI compatibility. Keep the port 8113 workbench independent of USB control. Expose no debug, reset or update commands over HTTP. Commit locally.
