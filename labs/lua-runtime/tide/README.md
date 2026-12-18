# Tide · a Lua duet for Pico and Pico 2

The Pico plays both parts. Over eight bars the high voice sweeps CC 74 while the low part holds pairs of notes. The instruments cycle through four contrasting program pairs, from Prism and Wire to Glass and Reed. When the score ends, Lua closes and the hardware stays ready for USB MIDI.

## Two ways to play

Use the image for the matching board. **Tide-pico.uf2** targets the original RP2040 Pico. **Tide-pico2.uf2** targets Pico 2 in RP2350 Arm mode. These experimental images replace the installed application. Keep a copy of the previous firmware. They are separate from Ensemble and have not been tested on physical boards.

1. With the serial console closed, open the miniMIDI Tide stereo input in a DAW at 48 kHz. The first active capture after boot triggers the performance once after half a second. Listen on headphones. MIDI events also go out over USB. Avoid routing the audio or MIDI return back into the device.
2. Alternatively, open **TIDE → START.HTM** in desktop Chrome or Edge. Choose **Connect Pico** first to cancel automatic start. Choose **Choose audio**, grant capture access and select the Tide input and your headphones. Choose **Monitor → Play score**. Try changing step from 152 to 110 or changing the root sequence. The spectrum displays captured USB audio. The green trace shows the 48 latest board heap readings, so short scripts may finish between readings.

Use **Stop all** for interrupted notes. Closing the serial link releases the standalone console and silences its generated notes. The disk is read-only. Edits live only in the page or in Pico RAM. The bundled plain-text SHOW.LUA corresponds to the embedded /flash/show.lua. From a serial terminal use these commands one at a time.

```text
run /flash/show.lua
:status
quiet
lua
x = 69
mm.midi.send(1,144,x,86)
mm.midi.send(1,128,x,0)
exit
```

The two-argument mm.dsp.patch(port,program) and mm.dsp.cc(port,number,value) bindings belong to this Duet firmware profile. Use ports 1 and 2, programs 0–3. The desktop Lua Studio uses its own instrument profile. The [Ensemble fragment](../ensemble/page.html) sends the same score as a single 457-byte eval command through the integrator's API. The USB team owns the shared transport and physical hardware.

## Build and verification

From labs/lua-runtime run **make tide** with the Pico SDK 2.1.1, TinyUSB, Arm GNU toolchain, picotool, Ninja, CMake, C++20 and Python 3 installed. The build uses PICO_SDK_PATH or /opt/pico-sdk and writes both UF2s, START.HTM and a host-rendered Tide.wav under build-tide/. No build step opens a device. The native renderer writes little-endian stereo PCM on the tested Linux x86-64 host.

**make tide-check** adds Chromium checks through Python Playwright. Set PLAYWRIGHT_PYTHON as needed. **python3 tests/arm.py --tide** additionally exercises the RP2040 Lua archives with Unicorn 2.1.4. The emulator test uses its own memory map and does not emulate the USB peripherals or measure real-time deadlines.

- The same upstream Lua, 96-instruction turns, Duet instrument bindings and Fixed16 DSP rack generated the host preview at 48 kHz, stereo, 64 frames per block. The test delivered 80 note-ons with 80 matching releases, 64 CC messages and 8 program changes. Both channels had signal and the rack reported no processing failures. The host clock advances by block. The preview is a render, not a hardware recording.
- RP2040 instruction emulation measured 17,986 requested Lua heap bytes at peak for the file and 17,978 for a single-line invocation. Both released the tracked heap, job records and shared 24 KiB interpreter stack. The synth, USB and recovery console have separate costs.
- The FAT12 checker extracted each drive and verified both FATs and file hashes. Chromium tests used a recording transport for Ensemble and a simulated Web Serial stream for the extracted standalone page at widths 350 and 1250 pixels. Audio capture permissions, timing, USB reliability and available hardware heap remain unverified.

## Credits and boundaries

This build reuses Jill's miniMIDI work and local USB descriptors lab Duet, Pico Drive and DSP VM snapshots from 17 December 2026. The Lua runtime, codec and scheduler are shared with this lab. The Duet registry and event adapter target the Fixed16 rack. The firmware adds automatic capture-triggered playback and the custom drive. The included duet.inc is the compiled Fixed16 package for duet.rack. To change it, build the CLI in tide/duet/vm with DSP_ARITHMETIC=FIXED and DSP_PRECISION=16, run its pack command on duet.rack and emit the resulting bytes as comma-separated integers.

See [Lua sources](../NOTICE.md), [Duet](duet/LICENSE), [VM credits](duet/vm/NOTICE.md), [Pico Drive](drive/LICENSE) and [SDK and USB notices](usb/NOTICES.txt). The firmware drive also carries NOTICE.TXT.
