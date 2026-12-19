# USB integrator handoff · DSP-VM

The physical RAM tests below assume the original single-Pico setup. Keep them off the [current three-YD harness](../../../environment/BENCH.md#earlier-test-scripts).

**[Harmony USB demo](../../docs/midi.md#two-usb-firmware-images)** · Run `tools/boards.sh` from the DSP-VM lab to build stock Pico and Pico 2 flash images. The adapter now accepts short MIDI 1.0 messages, including the original zero-velocity status. The Harmony firmware drains its generated return packets on the USB core. For the [RP2040 Harmony recording and burst tests](../../docs/midi.md#harmony-on-the-rp2040), run `pico/usb/harmony-ram.sh --bursts` from the DSP-VM lab on the assigned bench. The instructions below describe the earlier Prism RAM experiment.

**Start with Prism.** The USB kit can now run a complete DSP-VM rack from the same assembly that opens in Studio. The build packs the rack into a DVR1 image and embeds it in an SRAM-only firmware. Change one file and rebuild to change the instrument. No live patch upload is required or implemented.

```text
Six MIDI cables → USB service → instrument allocator → note, velocity, gate in B3
                                Motion writes B2 → two Tines voices → B1 → Master
Four USB inputs → DSP core → four USB returns      synth L/R · dry 3 · dry 4
```

All commands below start in the extracted kit root. The kit includes the original USB lab and a separate **vm-lab/** tree with the current assembler, engine and examples. The older **dsp-vm/** snapshot remains for the USB lab's earlier examples.

## Run the tested image on the shared RP2040

Use the assigned bench only. The supplied helper checks the target port, flash identity and separate debug probe. It rejects flash addresses and the RP2350 image in RAM mode. Close any DAW or web monitor first.

```sh
sh vm-smoke.sh
```

This loads the RP2040 Prism image into SRAM, waits for ALSA and CDC, runs 12 seconds of audio and MIDI, checks the capture and reboots the original firmware. The temporary serial is EEEEEEEEEEEEEEEE. The normal serial returns after reset. The result and four-channel recording land in **build/prism/**. The test checks all 27 note windows, two identical synth channels, a 440 Hz dry return on lane 3, a silent lane 4, final silence and the USB counters.

For a manual session on the same assigned bench, use the commands below. Play notes on any port or channel. CC1 controls LFO speed, CC74 brightness, CC71 tone and CC7 volume.

```sh
make native
python3 host/deploy.py --ram artifacts/vm/prism-pico-ram.uf2
python3 host/console.py "engine 1" clear
# Play MIDI and route four-channel USB audio here.
python3 host/console.py status quiet
python3 host/deploy.py --ram --reset
```

If testing is interrupted, use the final reset command to return to the original firmware or power cycle the target. For a different board use its BOOTSEL drive and the matching image. The lab helper is tied to the assigned RP2040 and probe. Both supplied Prism images target SRAM. Only the RP2040 image has run on hardware.

## Replace the patch

Use the SDK, compiler and host tools in the USB lab instructions. Set PICO_SDK_PATH. The wrapper builds the PC assembler and the selected Arm image. Its default profile is six MIDI ports and four PCM16 channels each way. Outputs are **build/vm-pico/mm_usb.uf2** and **build/vm-pico/patch.dvr**, or **build/vm-pico2/** for the second target.

```sh
sh vm-lab/pico/usb/build.sh vm-lab/examples/prism.rack pico
sh vm-lab/pico/usb/build.sh vm-lab/examples/prism.rack pico2
sh vm-lab/pico/usb/build.sh vm-lab/examples/usb-gain.rack pico
python3 host/deploy.py --ram build/vm-pico/mm_usb.uf2
python3 host/engine.py --test rack --out build/gain
python3 host/deploy.py --ram --reset
```

Gain routes playback 1 to both synth returns with CC74. The last three commands passed on the bench. To use your own rack, replace the first argument with a path to its source. For a single .dsp program put an `@part MyPart - mix` line before the program and save it as a .rack. Check the build output and in-use memory for large patches. The loader allocates programs, private buffers, instrument state and VM instances after boot. An image fitting in SRAM does not guarantee room for every rack.

## Integration contract

- Core 0 services USB. Core 1 runs every DSP voice at 48 kHz, in declaration order. The adapter implements the USB kit's existing `engine.hpp` interface in **vm-lab/pico/usb/engine.cpp**. It passes interleaved PCM16 to the rack without float conversion, then sums fixed samples into 32-bit accumulators and saturates.
- `init()` loads and validates the package once. `reset()` clears voices, controllers, buffers and history on arm, quiet or overflow. Each block accepts up to 16 ordered note and CC packets at frame zero. Note On with zero velocity is Note Off. The Rack handles sustain and voice stealing. A fault disables the affected VM. A new attack can reinitialize a disabled voice. A failed engine call mutes until re-armed.
- Use `@track` and muted parts for explicit lane assignments. A mono part in mix mode feeds all outputs. Prism sends B1 to outputs 1 and 2, and uses B4 and B5 for the dry returns. Every track index in source starts at zero.
- Fixed16, 32-bit phase, 15-bit interpolation weights and rounding are the tested USB defaults. `DSP_NATIVE_CHAIN=OFF` disables the grouped-call shortcut for comparison. `DSP_FM_WEIGHT_BITS=24` and `DSP_FM_ROUND=OFF` reproduce the lookup arithmetic in the assembly reference. Set these environment variables before invoking build.sh. The standalone Float32 Pico 2 probe also cross-builds. The USB adapter uses Fixed16 on both targets.
- The kit contains a small timer portability change in firmware/device.cpp and RAM handling in host/deploy.py. The corresponding diffs in **vm-lab/pico/usb/** are for applying to the earlier USB kit. They are already applied here. Keep the original kit's source, hardware setup and recovery instructions in **USB-HANDOFF.md**.

## Reference runs

The 60-second Prism performance completed 45,172 blocks with zero misses, 40.26% average DSP load and a 788 µs maximum block. The packaged gain test peaked at 160 µs. The RP2040 deadline is 1,333⅓ µs. Check **artifacts/vm/** for firmware, patches, test events and raw JSON. See **vm-lab/docs/prism.md** for the operator comparison.
