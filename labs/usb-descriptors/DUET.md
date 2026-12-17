# miniMIDI Duet

[Flash the RP2040 image](artifacts/miniMIDI-duet.uf2) · [Listen to USB capture](artifacts/duet.wav) · [Measurements](artifacts/duet-results.json)

Hold BOOTSEL while plugging in the Pico. Copy the UF2 onto RPI-RP2. After reconnect, open **DUET → START.HTM** in desktop Chrome or Edge. Choose **Connect Pico → Enable audio → Play duet**. Grant serial and microphone access and choose miniMIDI Duet for capture. Keep system output on headphones to avoid feedback. A DAW can monitor the same stereo return.

The page is self-contained and works offline. The read-only disk also holds the Lua score, DSP rack source and checksums. Browser serial and audio permissions still need a user gesture.

| MIDI in and out | Program Change 0 → 3 | Voices |
| --- | --- | --- |
| 1 · Prism | Prism, Mist, Spark, Glass | 2 × six-operator FM |
| 2 · Reed | Reed, Bass, Flute, Wire | 2 × two-operator FM |

These are four parameter presets per instrument. Any MIDI channel works. A third held note on a port replaces its oldest voice. CC 74 controls depth, 71 tone, 73 attack, 72 release, 7 volume and 64 sustain. Browser keys and Lua feed the rack and send MIDI back on the corresponding port. Incoming MIDI arms the rack. Use standard playing mode with echo off to avoid loops.

USB stereo playback passes through at unity while armed. The Pico mixes Prism toward the left and Reed toward the right into one stereo capture pair at 48 kHz, 16 bit. Leave headroom for the synth.

## USB playback effects

Computer playback → Duet stereo OUT → dry stereo + DSP-VM Space send → Duet stereo IN → headphones.

1. Choose **Enable audio**. Select the Duet capture input, a separate pair of headphones for listening, and Duet as the test output. If browser output selection is unavailable, set headphones as the system output and use another app to play to Duet.
2. Select **Echo → Test USB path**. The browser sends a short chirp to the Pico. The return meter shows what comes back. A moving meter with no sound points to the listening device or its volume. A flat meter means check the input, the USB playback device and the DSP status. **Play duet** tests the synth separately.
3. For music, assign an app or DAW playback to Duet. Never route the monitored return back to Duet. Use one monitor path only.

Serial command `fx MODE SEND [0|1]` arms the rack. Modes 0–3 are Dry, Echo, Reverb and Drive. Send ranges from 0 to 127. Try `fx 1 88`. Stop all resets to dry. After stopping, reselect the effect. The optional third value includes the synth when set to 1. Try `fx 1 88 1` or tick **Include synth**.

The Space part takes (L+R)/2 into a VM low-pass and one shared native kernel. Echo and four-line feedback reverb reuse 3,840 bytes of delay memory at 12 kHz. Drive runs at 48 kHz. The wet signal returns equally to L/R. Opposite-polarity inputs cancel in the send. This embedded VM build uses 64-frame buffers and a single Space instance.

[Captured dry, echo, reverb, drive](artifacts/duet-fx.wav) · Run `python3 host/check_fx.py` on an idle board to repeat the left-only chirp test. It checks the unprocessed stereo marker and timing on the right channel. The browser test used Chromium, a Web Serial relay, PulseAudio pipes to the board and a virtual listening device. One host capture overrun occurred while starting the pipe bridge. Direct ALSA effect tests reported none.

## Live coding

Use the page console or a USB CDC terminal with DTR, one client at a time. Send one command per line. The first four lines below open a persistent shell, select Spark, play a short note and close the shell. The final line runs the full score.

```lua
lua
?mm.dsp.patch(1,2)
mm.midi.send(1,144,60,90) mm.sleep(350) mm.midi.send(1,128,60,0)
exit
run /flash/duet.lua
```

Try `eval print(_VERSION)`, `program 2 3`, `cc 2 74 40`, `status` and `quiet`. Stop all resets the instruments and closes Lua. The page editor sends short scripts as one line, so omit line comments. The embedded Lua 5.4.8 runtime runs bounded jobs on core 0. Core 1 runs the Fixed16 DSP-VM rack in 64-frame blocks.

## Bench and rebuild

On a 125 MHz RP2040 with stereo USB active both ways, four held voices with reverb enabled plus Lua commands used 10.86% of core 0 and 67.09% of core 1 on average. The score averaged 10.33% and 58.34%. Its slowest block took 1,291 µs of 1,333 µs. Both short runs reported zero misses, overruns, underruns or MIDI drops. Average spare CPU is not a guaranteed per-block budget.

Use GNU Make, C++20, Python 3.11, CMake, Ninja, Arm GNU, picotool 2.1.1 and Pico SDK 2.1.1 with TinyUSB. Set PICO_SDK_PATH and run `make duet` for `build/duet/mm_usb.uf2`. Run `make duet-kit` to refresh the image and source bundle. Historical measurements and audio reflect the tested build. On an idle Linux bench with ALSA utilities, `python3 host/duet.py` captures a fresh WAV and JSON under build and checks stereo passthrough, both MIDI directions, Lua and load.

The DSP-VM and Lua sources are snapshots of the local lab worktrees on 17 December 2026. See [VM credits](engine/duet/vm/NOTICE.md), [Lua credits](engine/duet/lua/NOTICE.md), [Lua license](engine/duet/lua/vendor/LUA-LICENSE.txt) and [SDK notices](artifacts/NOTICES.txt). The adapter caches reset state and 48 kHz MIDI steps and uses fixed-point controller scaling. Edit engine/duet/duet.rack for the two instruments, engine.cpp for presets, lua/examples/duet.lua for the score and start.html for the offline UI.

## APC Key 25 mk2 on the computer

[Knob map](artifacts/APC-keys.png) · [Print](artifacts/APC-keys.pdf)

1. Plug both the APC and Duet into your computer. Leave START.HTM open for audio monitoring and serial readback.
2. Open **APC patchbay**. By default the WebAssembly router uses virtual devices and stays silent. Click **Set up live MIDI** in desktop Chrome or Edge and allow Web MIDI.
3. Choose Duet Prism and Reed as outputs. For a physical APC select the first input for keys, second for panel and second output for LEDs. Choose **Start live MIDI** and keep this tab open. Without an APC, click the APC keys row label for a test note and use the on-screen controls.
4. Tap pad 2 to layer both. Turn knob 4 clockwise one step from Dry for Echo. Knob 8 adjusts the send. The Pico renders the sound. Dial positions are estimates, so check START.HTM for actual settings.

Duet reserves channel 15 on port A for relative CC 48–55. The bridge sends these controls to the synth. Rebuild the embedded page with `make apc-preview` before `make duet-kit` after changing the preview.
