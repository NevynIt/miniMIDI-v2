# USB composite device — real Pico experiment

**Goal:** complete Jill's USB device work into a working, reusable composite USB profile, recognized by a real computer and exercised on a Pico. Preserve the existing generator/descriptor work and turn it into actual firmware. Follow [shared guidance](../AGENTS.md).

## Original work

Read [uti/usb_descr](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/uti/usb_descr) and the original [src](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src): autogen_usb_descriptors.h, autogen_tusb_config.h, mod_USB.cpp, mod_USB_Audio.cpp, mod_USB_MIDI.cpp, mod_USB_CDC.cpp and mod_USB_MSC.cpp. There is already composite descriptor generation, stereo audio callbacks and time-indexed buffering to build on. Do not assume the old implementation has been verified for the new profile.

## Full experiment

Deliver a standalone Pico SDK/TinyUSB firmware and useful host tooling. The target composite profile is four bidirectional MIDI 1.0 virtual cables, two stereo audio pairs in each direction (four channels in, four out), fixed PCM16 at 48 kHz, CDC and MSC. Investigate three stereo pairs each way as an additional profile: establish the full-speed USB bandwidth, worst-case packet sizes, feedback/clocking, endpoint and RP2040 USB DPRAM constraints rather than claiming all combinations fit. Prefer a multichannel stream in each direction where appropriate; make stereo-pair routing and actual host exposure understandable. If the host exposes one multichannel device, distinguish that from multiple independent stereo devices.

Demonstrate independent per-channel test tones, full-duplex audio loopback/recording and MIDI echo on all four cables. CDC provides diagnostics. For MSC use a harmless synthetic/test image or other explicitly authorized storage, never the host disk. No synth, DSP-VM or TDM dependency: simple generated samples and local buffers suffice. Verify enumeration, actual MIDI/audio transfers, channel mapping, stable sustained duplex operation, reconnect/reset and any resource limits on the real host and Pico. Retain a known-working firmware artifact and recovery instructions.

Keep the portable C++ descriptor model/generator, inspection, validation, firmware-facing export and useful browser workbench from the original assignment. Use the actual stack profile, not a disconnected UI model. Make host-side scripts/examples practical for replaying and measuring audio/MIDI. USB conformance and other operating systems are not established by one Linux bench.

## Hardware

Use the [USB bench](../environment/USB.md) only when Jill authorizes this agent. The main Pico is the target; the second Pico is its debug probe. Confirm model, USB ports and SWD recovery before deploying. Flash, reset and debug the target via OpenOCD or picotool as appropriate; leave the probe firmware untouched. Other agents must not use the bench concurrently. Report actual hardware results and any unsupported configurations. Keep all experiment changes in this lab; production firmware integration comes later.
