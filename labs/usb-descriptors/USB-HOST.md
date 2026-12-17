# miniMIDI · standalone USB synth

[RP2040 Pico](artifacts/miniMIDI-host-pico.uf2) · [RP2350 Pico 2](artifacts/miniMIDI-host-pico2.uf2) · [Back to Duet on RP2040](artifacts/miniMIDI-duet.uf2)

**Experimental.** Both non-W board images were compiled and checked with picotool. Native tests ran the same Fixed16 DSP-VM rack and audio scheduler with simulated USB transfers. Physical host enumeration, audio timing, hub behavior and sound still need a hardware test. The shared bench remains a USB device.

**First listen** · [Two-note startup cue](artifacts/host-startup.wav) rendered by the native test. The Pico sends this automatically when playback starts. No keyboard or computer is required.

## Try a USB headset adapter

```text
Pico USB host ── OTG adapter ── powered hub ┬── USB MIDI keyboard
                                            └── USB headset adapter → headphones
Pico GP0 TX ── optional 3.3 V UART RX for logs
```

1. With external power removed, hold BOOTSEL while connecting to the computer and copy the matching UF2. Disconnect after flashing. The running image owns the native USB port as a host, so the computer gets no disk, audio, MIDI, serial or HTML page.
2. Use a host adapter or carrier with a regulated, current-limited 5 V VBUS supply and common ground. On a stock Pico, VSYS alone does not feed USB VBUS. Avoid backfeeding the computer or tying independent 5 V supplies together. Disconnect the computer before enabling external VBUS. Use a self-powered hub that does not feed power upstream. See [Raspberry Pi’s host power guidance, pages 18–19](https://datasheets.raspberrypi.com/rp2040/hardware_design_with_rp2040.pdf).
3. Start with the headset adapter alone and the listening level low. Listen for two short rising notes. Add the keyboard through the hub. Without an APC, play on MIDI channel 1 for Prism and 2 for Reed. Each has two voices. Program Change 0–3 picks a preset per instrument. The other channels play Prism. Keep MIDI thru disabled on external gear.
4. Use headphones and raise **CC91** slowly to mix the mic with reverb into playback. Zero mutes monitoring. Capture runs while muted, with only the peak level reported over UART. Audio is not stored. A mono mic feeds both sides. A headset with hardware mute or its own volume controls may need adjustment.
5. To restore device mode, power down, disconnect the hub and external supply, then use BOOTSEL again with the matching device firmware. Duet here targets RP2040 only. No SD card or persistent role setting is required.

| Onboard LED every 2 seconds | Meaning |
|---|---|
| 1 short | Waiting for enumeration |
| 2 short | Hub or other USB device configured |
| 3 short | MIDI endpoint found |
| 4 short | At least one source → different destination |
| Extra long pulse | AudioStreaming descriptor seen, playback unconfirmed |
| Mostly lit with a short dark gap | Host has completed playback packets. This takes precedence over flash counts and cannot confirm audible sound. |
| Quick light on keypress | Channel message received |

For logs, connect **GP0 TX → RX** of a 3.3 V USB UART adapter and GND → GND, leaving power pins disconnected. Open 115200 baud 8N1 before powering the host. A second computer is optional. The first log shows IDs, speed, MIDI endpoints, AudioStreaming alternates, packet limits and raw class-specific bytes. Every three seconds it prints hub count, MIDI RX/TX, playback packets, skipped frames, FIFO underruns, DSP faults and microphone capture count and peak if active. A rising packet count with silence means check volume and output routing. If counts stay at zero, capture the enumeration log. For a useful test record, save the log from startup through a keypress and unplug.

## APC Key 25 mk2 patchbay

[Knob map](artifacts/APC-keys.png) · [Try the grid offline or live](artifacts/apc.html) · [GridPico reference](https://github.com/NevynIt/gridpico/tree/2fa0706/frontends/apc)

Plug in the APC and a USB audio adapter. The top row starts on Prism. **Tap the second pad** to layer Reed. Turn off the first pad while playing to hear Reed alone. The engine releases the removed part. The eighth pad mutes the row and restores its patch on the next press.

| Source ↓ | 1 | 2 | 3–7 | 8 |
|---|---|---|---|---|
| APC keys | Prism | Reed | USB peers 1–5 | Mute |
| USB peers 1–4 | Prism | Reed | Other USB peers | Mute |

Hold **Shift** to show USB peers 1–5. USB numbers are MIDI discovery slots in the UART log. A sound-only adapter takes no slot. Green means routed, amber means selected but muted or waiting for the endpoint, dim means available, red means muted. A dark pad can indicate an unavailable or self route. The offline preview runs the C++ patchbay in WebAssembly and traces notes without sound. [Live MIDI](DUET.md#apc-key-25-mk2-on-the-computer) runs the same router in the browser with the device UF2. With the host UF2 the Pico owns the hub and runs the router directly. No browser or mounted drive is involved.

Knobs 1–3 and 5–7 select patch, FM depth and level for Prism and Reed respectively. Knob 4 selects Dry, Echo, Reverb or Drive. Knob 8 sets send. Host starts with Reverb on the mic. Moving either FX knob includes both synths in the send. Device mode starts dry.

On the first verified APC connection the host releases the old broadcast routes and starts with Prism only on each input. External routes are opt-in. The two local synth columns replace channel-based part selection. Each source gets an internal channel to isolate releases. External messages retain the original channel and merge to cable 0. Disconnect or mute sends sustain-off and all-sound-off on affected external channels. Shared external channels can silence other senders too.

The patchbay stays active until reboot even if the APC disconnects. Matching USB vendor, product and hub path can reclaim a reserved slot after replug, including when its USB address changes. Slots are reused when full. This is RAM state. Identical units swapped at the same socket are indistinguishable. One APC and up to five other MIDI peers fit the panel, subject to the overall USB device limit. Unplugging the APC leaves the other routes running.

**Discovery and attribution.** Adapted from NevynIt's GridPico revision 2fa0706, including the Pico role fixture, button edge handling, pad orientation and feedback protocol. See [MIT license](usb-host/GRIDPICO-LICENSE). Recognition requires 09e8:004e on MIDIStreaming interface 1 with two cables in each direction. Cable 0 carries the keyboard. Cable 1 carries panel input and RGB feedback (status 0x96). Panel CC 48–55 control Duet. Unassigned panel controls are consumed. A second APC or a mismatched layout with that USB ID is ignored. The original non-mk2 model is unqualified. Physical discovery, pad colors and keybed still need verification on hardware.

## Routing without an APC

The first bulk IN and OUT pair per device on USB MIDI 1.0 alternate zero is eligible. All input cables merge onto cable zero of **every other** available output device. Channel voice messages retain channel and data, including notes, pressure, CC, program changes and pitch bend. System messages, clock, SysEx, MIDI 2.0 UMP and vendor protocols are excluded. Disconnecting a source or overflowing a destination queue clears pending events and sends sustain-off and all-sound-off on used channels. This can silence another player on a shared destination.

Configured for six devices, two hub addresses, a 4 KiB configuration descriptor limit and one native full-speed bus. Start with a simple powered hub. The bundled SDK hub driver rejects multi-TT protocol 2. A stalled endpoint may require unplugging and reconnecting.

## Audio at runtime

One class-compliant sound device at a time. Core 0 handles USB host transfers and core 1 renders the Duet rack in 64-frame blocks at 48 kHz. There is no model whitelist. The host checks advertised Type I PCM alternates, tries 48 kHz then 44.1 kHz and prefers stereo. It can downmix to mono or use the first two channels of a larger mode. Supported slots are 2, 3 or 4 bytes with at least 16 valid bits. Audio uses 16-bit internal samples and simple sample repetition or skipping for rate conversion.

- UAC1 supports discrete and continuous rates and endpoint sampling-frequency control. A fixed endpoint uses the first preferred advertised rate. UAC1 mic rates also include 8, 16 and 32 kHz.
- Basic UAC2 reads the current rate from one clock source. Clock switching, multiple clocks, implicit feedback, hardware mixers and vendor protocols are outside this build. Asynchronous playback needs explicit feedback. The scheduler uses 1 ms data endpoints.
- The parser retains up to 16 modes per device. A conservative 960-byte combined reservation per frame leaves time for bus overhead. If the mic cannot fit, playback proceeds alone. Repeated mic errors disable capture. Failed playback modes are retired until replug, then the host tries remaining candidates. USB MIDI routing remains independent.
- The host borrows EPX between TinyUSB control transactions with a separate 1 KiB DPRAM buffer. It starts transfers just after observing SOF and limits each frame to an 840 µs window. Hub enumeration can cause audio gaps. This experimental register-level path requires bench validation. See [RP2040 host controller §4.1.2.9](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf) and [the SDK controller driver](https://github.com/hathach/tinyusb/blob/86ad6e56c1700e85f1c5678607a762cfe3aa2f47/src/portable/raspberrypi/rp2040/hcd_rp2040.c).

## Larger interfaces, including MiniFuse 4

```text
Pico host ── OTG ── MiniFuse 4 USB-C upstream   [MiniFuse power adapter connected]
                         ├── rear USB-A ── keyboard
                         ├── MIDI OUT ── external synth   ← MIDI routing test
                         └── line outputs ── speakers     ← if a mode fits
```

The MiniFuse 4 already has [two USB-A hub ports that require its power adapter](https://support.arturia.com/hc/en-us/articles/6037585134876-MiniFuse-4-USB-Hub). Connect the Pico to the [USB-C computer port](https://support.arturia.com/hc/en-us/articles/6037720835484-MiniFuse-4-Connections). If enumeration fails, try the interface and keyboard as separate devices on a powered hub, then each individually. The internal hub can still exist in the USB topology.

The firmware makes the same connection attempt for every interface. A larger interface can still expose usable MIDI ports even if audio fails.

| At 48 kHz | Per direction per ms | Full-speed assessment |
|---|---:|---|
| 2 channels × 16 bits | 192 B | Plausible first target |
| 2 channels × 24 bits packed | 288 B | Within one packet |
| 6 channels × 32-bit slots | 1,152 B | Too large for one full-speed endpoint |

The [Linux MiniFuse 4 profile](https://raw.githubusercontent.com/alsa-project/alsa-ucm-conf/master/ucm2/USB-Audio/Arturia/Minifuse-4-HiFi.conf) maps stereo pairs into six S32_LE hardware channels both ways. That describes a known computer configuration, not proof of the wire format at full speed. Six 4-byte slots at 44.1 kHz would still average 1,058.4 bytes/ms. [Full-speed isochronous transfers](https://learn.microsoft.com/en-us/windows-hardware/drivers/usbcon/transfer-data-to-isochronous-endpoints) allow at most 1,023 bytes per endpoint per 1 ms frame. A hub cannot upgrade the upstream bus speed. A stereo app selection alone cannot shrink a six-channel device alternate.

Look for **AS**, **OUT** and the selected audio mode in the UART report. The initial 48 kHz size estimate alone does not establish support. The subsequent stream log shows what the host attempted.

## Build

Use Pico SDK 2.1.1 with its TinyUSB submodule, Arm GNU, picotool, Ninja, CMake, Make and a native C++20 compiler. Set PICO_SDK_PATH. Run `make test-host midi-host`. Run `make apc-preview` with Emscripten to regenerate the offline simulator. The two builds have separate CMake caches. The test writes stereo 48 kHz signed 16-bit little-endian PCM to build/startup.pcm. Simulated tests cover oversized alternates, 48 → 44.1 kHz fallback, mic loss, UAC2 clock selection, the startup sound, both instruments and MIDI isolation. The project uses TinyUSB's application host driver API, the SDK hub driver and the lab's USB MIDI packet conventions. See [SDK notices](artifacts/NOTICES.txt).
