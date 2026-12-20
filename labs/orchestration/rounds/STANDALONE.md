# R32 · Play the rig from the APC Key 25

Jill takes one programmed board to the instruments, connects the powered USB hub and turns it on. The APC shows which instruments are available. Jill plays each one, layers several or all of them under the same keys, changes a sound with a knob and returns to a single instrument. The computer stays behind.

## What goes in the bag

- Start with the headerless RP2350, using its USB connector and onboard resources. Assume no external RAM, GPIO controls, SD socket or second board. Establish the exact model, memory, power arrangement and USB host cable before a physical trial. Separate programming from standalone host operation.
- On the hub, expect the APC Key 25, other USB instruments, an optional USB audio interface feeding speakers and a USB storage device. Identify the actual interfaces on arrival. Distinguish instruments with their own outputs from sources that return digital audio. A MIDI connection alone supplies no audio to the mix.
- Compare a spare Zero or YD on a breadboard with SD and an optional speaker or microphone, or a second USB-only RP2350. Show which measured limit an extra board would remove. Keep the primary build useful on its own.

## Decide together once all R32 prerequisites are complete

The coordinator asks every [active lab](../../environment/labs.json) for a recommendation based on its results. USB Descriptors leads integration. Circulate one proposal to all owners, share objections and revise it together until everyone explicitly supports the same version. The team can agree on a recommendation while leaving meaningful choices for Jill. Missing replies remain pending.

For every candidate feature record working code and revision, dependencies, flash, peak internal SRAM including stacks and queues, CPU deadlines, USB endpoints and traffic, and what happens under overload. Separate measurements, estimates and unknowns. Measure the combined image before committing to a feature set.

| Contributors | Decision to settle |
|---|---|
| USB Descriptors, Stack Boot, Probe Hub | How to boot as host, enumerate nested hubs and composite devices, identify ports across restarts, diagnose faults without a console and recover over USB. |
| APC Emulator, Patchbay, Sequencer | How to select, layer and split instruments, keep keybed and panel distinct, show applied routes on pads, handle held notes and sustain, and expose Panic. Price recording, loops and score controls. |
| DSP-VM, Audio Buffers, Object Store | What local voices, samples, effects and mixing fit beside USB MIDI, audio and read-only mass storage. Test contention and graceful fallback when optional devices stall or disappear. |
| mMedia, Lua Runtime, Virtual Rig | How to prepare samples and projects off-board, finish setup before play and repeat the same performance and failure cases offline. |

Use the [R19 digital return](../../usb-descriptors/r19/README.md), [R20 physical APC observations](../../apc-emulator/hardware/README.md), [R31 controls](../../apc-emulator/surfaces/INTEGRATION.md) and later ledger results. Check which work still depended on a browser or host process.

Use the R33 measurements to budget real voice and effect capacity. Use R34 to price external UI assets against flash, RAM, storage latency and USB roles. Demonstrate how to enter maintenance mode over USB and return to BOOTSEL via serial. Preserve that path on the unattended board. A performance mode that takes over the USB port must have a verified way back to maintenance before deployment.

## Review record

The coordinator keeps this record current across sessions. Record each lab’s recommendation, any objection and the version it supports. Keep the agreed proposal here or link it here.

| Lab | Recommendation or concern | Agreed version |
|---|---|---|
| usb-descriptors | — | — |
| stack-boot | — | — |
| probe-hub | — | — |
| apc-emulator | — | — |
| patchbay | — | — |
| sequencer | — | — |
| dsp-vm | — | — |
| audio-buffers | — | — |
| object-store | — | — |
| mmedia | — | — |
| lua-runtime | — | — |
| virtual-rig | — | — |

**Team proposal** · Pending review.

**Proposed rounds** · During the team discussion and Jill’s interview, record each suggested experiment here with the question it answers and the design choice its result could change.

**Interview with Jill** · After everyone agrees, the coordinator walks Jill through playing the proposed rig in the coordinator chat. Ask one significant question at a time. Explain the team’s recommendation, alternatives and practical tradeoffs. Give Jill room to challenge the design. Record her answers and reasons as the interview proceeds, then summarize what changed and what still needs testing.

**Decision log** · 20 Dec 2026 — Jill welcomed additional rounds before the unified firmware build. The team will agree on a proposal first, then review it with Jill and decide together which experiments to run.

20 Dec 2026 — Jill started R35 as a continuation of R17. Wait for R29 and R35 before convening the team. Use R35’s results to budget shared native code, tables and the VM in SRAM.

20 Dec 2026 — R29 and R35 finished. Jill added R36 to measure the pool on the physical RP2350. Wait for that handback too. Bring [Jill’s rig and playing ideas](R32-START.md) and the [draft companion guide](R32-GUIDE.html) to all twelve owners. Keep the hardware options and controls open for discussion.

## After the interview

Give each agreed experiment a fresh ID, one owner, one question, an acceptance test and a handoff. Insert them before [R32](PLAN.md), add their dependencies and regenerate the map. Run one at a time through the coordinator. Keep the final claim free until the investigations are complete.

## Prove the build

1. Boot without a PC. Discover instruments regardless of attachment order. Try identical devices, multiple MIDI cables, an unsupported interface, a missing controller and reconnection during a held chord. Show how to select each destination and recover deliberately. Respect the existing live route and jump semantics.
2. Exercise keys, velocity, sustain, knobs, pad feedback, program selection and transport. Compare one destination with all destinations. Load a known project or sample from read-only USB mass storage while playing. Test the USB audio interface with a supported digital source. Measure simultaneous loads, missed events, worst timing, underruns and memory headroom. Check the MIDI path with each optional device absent or stalled.
3. Keep media read-only and preserve the debug probe and installed rig. Follow the [bench handback](../../environment/BENCH.md) and [USB procedure](../../environment/USB.md). Use silent, private digital tests overnight. No speaker, headphone or microphone use without a fresh audio window.
4. Produce a reproducible UF2, checksum, build settings and recovery image or backup. Verify the assigned board by model, port, full UID and current image before deployment. Never flash on detection. Test the deployed image after a cold start away from the PC with Jill's actual gear. Record which devices worked and any physical checks still pending.
5. Hand Jill a short hookup diagram, APC control card, first-song exercise and recovery steps. Keep the release and evidence local. A build or simulated performance alone leaves physical deployment and standalone verification open.
