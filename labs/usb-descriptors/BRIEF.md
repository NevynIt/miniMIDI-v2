# USB composite device — real Pico experiment

**[RP2350 target and planned 8 MiB PSRAM](../orchestration/rounds/TARGET.md)** · Keep the browser responsible for producing small [sample indexes](../orchestration/rounds/SAMPLER.md). Keep libraries on their original media. Preserve read-only USB snapshots and avoid competing filesystem owners.

**Goal** — Turn Jill’s USB work into a reusable composite device on a real Pico. Show what a musician can play and record through one USB cable, and how much CPU time remains for miniMIDI. Follow the [shared guidance](../AGENTS.md) and [lab terminology](GLOSSARY.md).

Prototype choices an experiment can settle. Compare candidates with the same workload, record what changed and recommend an option from the evidence. Leave product priorities and preferences to Jill.

## Original work

Read [uti/usb_descr](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/uti/usb_descr) and the original [src](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src): autogen_usb_descriptors.h, autogen_tusb_config.h, mod_USB.cpp, mod_USB_Audio.cpp, mod_USB_MIDI.cpp, mod_USB_CDC.cpp and mod_USB_MSC.cpp. There is already composite descriptor generation, stereo audio callbacks and time-indexed buffering to build on. Do not assume the old implementation has been verified for the new profile.

## Build one profile end to end

- Deliver standalone Pico SDK/TinyUSB firmware with four bidirectional MIDI 1.0 virtual cables, 4×4 audio at fixed 48 kHz PCM16, CDC diagnostics and MSC. Use only a synthetic test image or other explicitly authorized storage. Never expose a host disk.
- Share the portable C++ profile, descriptor generator, inspector, validator and firmware export between native tools and the interactive WASM workbench. Compare exported settings and descriptor bytes with what Linux reads from the flashed board. Include a regression for the original MSC OUT mismatch (`autogen_tusb_config.h` names endpoint 7, `autogen_usb_descriptors.h` encodes 6).
- Present one multichannel audio device with one stream per direction. Show how to route stereo pairs 1–2 and 3–4 and which devices and ports the host actually exposes. Both pairs belong to the same device.
- Use the [Pico’s audio clock](docs/adr/0001-pico-audio-clock.md) and report its rate to the host through USB feedback. Verify that local audio time continues when the host stops and restarts a stream.
- Keep all four MIDI cables equivalent. Make their names configurable in the profile. A label never reserves a cable for a particular role.
- Give the browser workbench two uses. Design and validate profiles offline. When connected, run demos on the real Pico and inspect measurements, including per-core CPU load. Clearly identify the source of each result.
- Investigate 6×6 with the other functions present. Account for full-speed bus time, worst-case packet sizes, clocking and feedback, endpoints and RP2040 USB DPRAM. Identify the first limiting resource or verify a viable profile on hardware.

Boot silent. Let the serial and browser consoles independently control tones, loopback and MIDI echo without reflashing. Keep digital loopback bit-perfect and leave gain and mute to the DAW.

## Prove the round trip

Provide replayable Linux host scripts and examples. Use local buffers and generated samples without a synth, DSP-VM or TDM dependency.

1. Record a distinct tone on each channel. Send identifiable sample sequences through full-duplex loopback and compare the recording after aligning its delay. Check channel swaps, gaps, repeats and drift. Measure round-trip latency with host buffer settings recorded.
2. Echo distinct, simultaneous MIDI sequences on all four cables. Compare sent and received messages per cable, including order, missing releases and timing. Run this alongside audio, with diagnostics active and idle.
3. Check playback and capture separately, together and across stream restarts, resets and reconnects. Verify fresh data after recovery. Record which USB functions saw real traffic, including any bench restrictions on storage access.
4. Keep a reproducible record of the firmware, host settings, workload, duration and observed errors. Retain the known-working firmware image and recovery instructions. Limit hardware claims to the tested setup. A Linux run alone establishes neither USB conformance nor compatibility with other operating systems.

## CPU headroom

Keep USB services on core 0 and [reserve core 1 for audio](docs/adr/0002-audio-core.md). Show how much processing time remains for the rest of miniMIDI. Measure both Pico cores at idle, during each demo and under combined USB traffic. Report average and peak load per core through CDC and the host tools. Include interrupt time, state the measurement window and clock speed, and account for profiling overhead.

During sustained duplex audio and MIDI echo, add controlled background work in steps. Report how many extra microseconds per millisecond each core sustained without audio dropouts or lost MIDI events, along with the test duration. Distinguish observed headroom from a guaranteed timing budget.

Separate USB service cost from tone generation, measurement and artificial load. Compare continuous load with periodic bursts at the same average load. Use the [proposed 64-frame audio period](../../docs/firmware-research/03-dsp-and-synth.md#first-benchmark-and-pass-criteria) as a reference for future DSP. Record missed deadlines and the worst observed delay even when average CPU use looks low.

Sweep buffering and recommend the lowest measured latency that survives a useful DSP load. Run simultaneous traffic for 30 minutes with zero detected dropouts or MIDI losses. Then increase artificial work until the first failure or the practical test limit.

## Hardware

Use the [USB bench](../environment/USB.md) only when Jill authorizes this agent. The main Pico is the target; the second Pico is its debug probe. Confirm model, USB ports and SWD recovery before deploying. Flash, reset and debug the target via OpenOCD or picotool as appropriate; leave the probe firmware untouched. Other agents must not use the bench concurrently. Report actual hardware results and any unsupported configurations. Keep all experiment changes in this lab; production firmware integration comes later.
