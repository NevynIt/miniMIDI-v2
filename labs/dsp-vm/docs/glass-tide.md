# Glass Tide

An eight-bar performance for six FM voices. Take the keys away from the score with one note.

**[Play here](https://ai.dweomyr.it/minimidi/dsp-vm/tide.html)** · **[Pico](../artifacts/dsp-vm-tide-pico-rp2040.uf2)** · **[Pico 2](../artifacts/dsp-vm-tide-pico2-rp2350.uf2)**

## Play it

1. **Browser** · Choose Play here. The page carries the compiled instrument. Save the single HTML file to play offline. A modern browser with AudioWorklet and a 48 kHz audio context is required.
2. **Board** · Hold BOOTSEL while connecting a stock board with a USB data cable. Copy its UF2 onto the mounted drive to replace the current firmware. When USB reconnects, the Pico starts playing and returning MIDI. Use headphones or speakers on the computer. Monitor the stereo **miniMIDI Glass Tide** input in a DAW at 48 kHz. Turn MIDI thru off.
3. **Board controls** · Open **MINIMIDI → START.HTM** in desktop Chrome or Edge and choose Connect Pico. To listen without a DAW, select Monitor USB. The browser may request microphone permission to identify audio inputs. The panel only monitors the named Glass Tide device. If the OS hides that name, use the DAW. Closing the page releases the keys you held there and leaves the board running.

Listen for the first D major chord turning minor. Hold **A** on the keyboard, then switch between **Major** and **Minor**. D4 and A4 hold while F♯4 releases and F4 sounds. Add **G**. Lift **A** and the shared A4 stays up. Touch lower on a white key to play louder.

**Take over** releases the score and lets its echoes decay. Your first live note does this automatically. **Stop** also clears the delay and releases the returned MIDI notes. **Restart** starts on bar one with your current timbre settings.

## Connect a controller

Send MIDI to Glass Tide. The page and external controls reach the same instrument. Record the MIDI coming back on a separate track with its output disabled.

| CC | Control | Try it |
|---|---|---|
| 1 | Major 0–63, minor 64–127 | Change the third while holding a key. The score writes this too. |
| 74 | FM depth | Start near 20, then raise it for brighter overtones. |
| 71 | Modulator ratio | Each 32 values selects another multiple from 1× to 4×. Takes effect on attack. |
| 72 | Release | Higher values ring longer. The driver curves the rate before writing it to the shared panel. |
| 91 | Space | Stereo taps at 128 and 192 ms, with 256 ms feedback. |
| 7 | Output level | Zero mutes the audio. The MIDI continues. |
| 80 | Performance | Below 64 takes over. 64 and above restarts. |
| 120 or 123 | Stop | Clears voices, score and echo history. |

The score is eight bars of 4/4 at 117.1875 BPM. A sixteenth is 96 blocks of 64 stereo frames. The bar labels show the written harmony. The larger notes report the actual MIDI returned by Harmony. The notes show held pitches, so echoes can still be audible after the last note disappears.

## Follow one note

```text
score or live C4 → Harmony → D4  F♯4  A4 → returned USB MIDI
                              ↓
                    Keys assigns voices → B3
                              ↓
shared panel B5 → FM pair + gain per voice → sum → stereo delay → USB audio
```

[Harmony](../examples/harmony.rack) owns the MIDI logic. The build reuses its MIDI insert and replaces Chimes with the [Tide voice](../pico/usb/tide.dsp). Each voice reads its note and velocity from a three-cell slot in B3. B5 holds the shared FM depth, ratio and release rate. The native FM pair and gain stage run in the VM’s compiled sample chain.

**Get the assembly** in the browser or open **TIDE.TXT** on the drive for the actual rack source. The [demo driver](../pico/usb/tide.hpp) supplies the eight bars, writes B5 and mixes the stereo delay after the rack. Those parts stay in C++ when you open the rack separately in Studio. The [Ensemble editor](../ensemble/HANDOFF.md) accepts individual slot programs. This complete rack has its own firmware.

The panel opts into feedback with CC119 at 127. Channel 16 then reports applied CC values, the sixteenth on CC116, and a snapshot of held pitches on connection using CC117 to clear and CC118 per pitch. CC119 at zero turns feedback off. Incoming controller values update the display without echoing commands back.

## Build and check

From the DSP-VM lab use the [board toolchain](../README.md#put-harmony-on-a-board) plus Emscripten for the browser. The browser test needs Node and Playwright for Python with Chromium.

```sh
tools/boards.sh --tide
tools/web.sh
python3 tests/tide.py
```

The board script stages the USB lab from the same checkout into an ignored build directory. It packs one Fixed16 rack, runs the native USB adapter test and builds both flash UF2s. The web build embeds that instrument and its assembly in `dist/tide.html`. The board page connects directly to the hardware. The test extracts both FAT12 drives, compares their files, checks the linked SRAM addresses, exercises the actual browser instrument and tests its USB UI against simulated ports. It also writes `build-tide/glass-tide.wav` from the host adapter.

**Measured on the host** · The first 16.384 seconds have 114 returned attacks, 128 score steps and 786,432 stereo frames. All PCM samples match between native Fixed16 and WASM. The highest absolute sample is 16,896. The native test also checks a late join, shared pitches, live control changes, release, mute and clearing the delay.

**Hardware limits** · Both UF2 families and board settings were checked. The render path and FM table run from SRAM, and the 24 KiB delay uses one ring. The board handles up to 16 incoming packets per audio block. Six voices can be stolen during dense play, and a pitch shared between keys is counted once. Glass Tide has no physical timing or enumeration result yet. [Earlier Harmony timings](midi.md#harmony-on-the-rp2040) cover a different build.
