# R32 · Play the rig from the APC Key 25

Jill takes one programmed board to the instruments, connects the powered USB hub and turns it on. The APC shows which instruments are available. Jill plays each one, layers several or all of them under the same keys, changes a sound with a knob and returns to a single instrument. The computer stays behind.

## What goes in the bag

- Start with the headerless RP2350, using its USB connector and onboard resources. Assume no external RAM, GPIO controls, SD socket or second board. Establish the exact model, memory, power arrangement and USB host cable before a physical trial. Separate programming from standalone host operation.
- On the hub, expect the APC Key 25, other USB instruments, an optional USB audio interface feeding speakers and a USB storage device. Identify the actual interfaces on arrival. Distinguish instruments with their own outputs from sources that return digital audio. A MIDI connection alone supplies no audio to the mix.
- Compare a spare Zero or YD on a breadboard with SD and an optional speaker or microphone, or a second USB-only RP2350. Show which measured limit an extra board would remove. Keep the primary build useful on its own.

## Decide together after R01–R31, R33 and R34

The coordinator collects short recommendations from the existing lab owners and circulates a single proposed build for review. USB Descriptors leads integration. For every candidate feature record working code and revision, dependencies, flash, peak internal SRAM including stacks and queues, CPU deadlines, USB endpoints and traffic, and what happens under overload. Separate measurements, estimates and unknowns. Measure the combined image before committing to a feature set.

| Contributors | Decision to settle |
|---|---|
| USB Descriptors, Stack Boot, Probe Hub | How to boot as host, enumerate nested hubs and composite devices, identify ports across restarts, diagnose faults without a console and recover over USB. |
| APC Emulator, Patchbay, Sequencer | How to select, layer and split instruments, keep keybed and panel distinct, show applied routes on pads, handle held notes and sustain, and expose Panic. Price recording, loops and score controls. |
| DSP-VM, Audio Buffers, Object Store | What local voices, samples, effects and mixing fit beside USB MIDI, audio and read-only mass storage. Test contention and graceful fallback when optional devices stall or disappear. |
| Lua Runtime, Virtual Rig | What setup can finish before play, what can be prepared off-board, and how to repeat the same performance and failure cases offline. |

Use the [R19 digital return](../../usb-descriptors/r19/README.md), [R20 physical APC observations](../../apc-emulator/hardware/README.md), [R31 controls](../../apc-emulator/surfaces/INTEGRATION.md) and later ledger results. Check which work still depended on a browser or host process.

Use the R33 measurements to budget real voice and effect capacity. Use R34 to price external UI assets against flash, RAM, storage latency and USB roles. Demonstrate how to enter maintenance mode over USB and return to BOOTSEL via serial. Preserve that path on the unattended board. A performance mode that takes over the USB port must have a verified way back to maintenance before deployment.

Turn unresolved decisions into a few bounded experiments. Give each a fresh ID, one owner, one question, an acceptance test and a handoff. Insert them before [R32](PLAN.md), add their dependencies and regenerate the map. Run one at a time through the coordinator. Keep the final claim free until the investigations are complete.

## Prove the build

1. Boot without a PC. Discover instruments regardless of attachment order. Try identical devices, multiple MIDI cables, an unsupported interface, a missing controller and reconnection during a held chord. Show how to select each destination and recover deliberately. Respect the existing live route and jump semantics.
2. Exercise keys, velocity, sustain, knobs, pad feedback, program selection and transport. Compare one destination with all destinations. Load a known project or sample from read-only USB mass storage while playing. Test the USB audio interface with a supported digital source. Measure simultaneous loads, missed events, worst timing, underruns and memory headroom. Check the MIDI path with each optional device absent or stalled.
3. Keep media read-only and preserve the debug probe and installed rig. Follow the [bench handback](../../environment/BENCH.md) and [USB procedure](../../environment/USB.md). Use silent, private digital tests overnight. No speaker, headphone or microphone use without a fresh audio window.
4. Produce a reproducible UF2, checksum, build settings and recovery image or backup. Verify the assigned board by model, port, full UID and current image before deployment. Never flash on detection. Test the deployed image after a cold start away from the PC with Jill's actual gear. Record which devices worked and any physical checks still pending.
5. Hand Jill a short hookup diagram, APC control card, first-song exercise and recovery steps. Keep the release and evidence local. A build or simulated performance alone leaves physical deployment and standalone verification open.
