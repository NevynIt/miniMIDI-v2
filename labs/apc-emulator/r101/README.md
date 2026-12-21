# APC Live R101 · Alpha digital player

[WeAct RP2350B, R95 restrictions](../artifacts/APC-Live-R101-weact_r80.uf2) · Offline build for the assigned panel operator only. **Keep the older APC-Live-weact_r80 image off R9.** That preview starts the unverified hub and uses the old pin layout.

From `labs/apc-emulator` run `bash r101/test.sh`, `bash r101/build.sh`, then `python3 r101/check.py`. The output is `build/r101/safe/apc_live.{elf,bin,uf2}`. Use Pico SDK in /opt/pico-sdk, Arm GNU, CMake, Ninja, Node, Python 3 and Emscripten in /opt/emsdk. The build reuses the APC USB source cache or extracts the pinned TinyUSB and Pico-PIO-USB objects from `PROBE_CACHE`. There is no flash or device discovery step.

## Operator card for R105

Use only under the current bench handback and assignment. R95 left GP18–21 released, local I²S, host and SD disabled. This player never initializes them. The default profile uses only native USB device, RAM and flash. No microphone, GP22, boot song, local sound or autoplay. The read-only drive's START.HTM opens the independent original browser synth. It does not control the board.

1. For the authorized operator, verify Alpha and load the specific R101 UF2 via its native ROM route. Leave speakers and monitoring off. The CDC console accepts uppercase commands terminated by LF. Send `INFO`. After startup expect `host=0 speaker=0 audio_oe=0 sd=0`, `bank=flash playing=0 panic=0`, master 83 and an increasing render counter. The four output-enable bits are GP18 through 21, least significant first. Any unexpected output is a stop condition.
2. Open the computer's native stereo 48 kHz PCM16 input for a digital check. It carries the post-master player, with PC playback discarded. Send `SHOW` once from stopped. The same 16-second score can start from Shift + Record on panel cable 1. It runs locally on Alpha without a USB clock, finishes stopped, and never clears Panic. This is a rehearsal on the current song, so reboot into factory state for comparison. It selects 120 BPM. K8 and Stop remain live. Run `STATS` after 16 seconds and look for frame 768000, takes 1, hits 109, peak 14113 and zero drops and rails from a fresh factory run. Check actual gaps, USB losses and worst block. Numerical references are offline expectations.
3. For live playing, Alpha's computer-facing MIDI cable numbers are zero-based. Cable 2 is Keys and pedal, 1 is Panel, 0 is the USB patchbay row and 3 the Guest row. Try `92 3e 64` then `82 3e 00` on 2 for D4. On 1 send `b0 37 01` to turn K8 up, `b0 37 7f` down. Play is note 91, Stop 81, Shift 98. Send note releases too. `PORTS` distinguishes physical APC, Bravo Sim, PC and replay. No attached device is required to run the bounded score.
4. Send `PANIC` or hold Shift and press Stop. Check zero post-queue output, then Record and SHOW must stay silent. Release the controls. A fresh Play edge or `PLAY` resumes. `STOP` stops and rewinds. End with `PANIC` and verify silence. CDC `REBOOT` requests a normal restart. `BOOTSEL` enters ROM. A four-second watchdog is fed only on render progress and a watchdog timeout selects ROM recovery. These paths require physical verification.

## Integration

Use `r101/player.hpp` for the portable owner and `r101/main.cpp` for core 0 USB, core 1 render and CDC. `player.drain(host)` precedes each `player.render(stereo)` of 48 frames. To inject off-rig bind `host.replay()` once and use `host.receive(id, {0x09,0x90,62,99}, us)` for a key or `{0x19,0x90,27,127}` for a pad, then matching releases. Detach the token at end. Replay is a separate origin. The local score calls Panel directly and has its own take counter.

The same Live eight strips, patchbay, clips, mixer, effects, 55 lamps and Kit metadata run here. Sample hooks compile only with APC_LIVE_SAMPLES. Files are RAM only in this test build. Power cycling restores the factory song. One writer owns each logical input port. Physical APC or Guest can take over their own ports. Detach retires the corresponding source, direct keys and attacks, preserving other owners and the song.

## Pinned inputs

- APC Live and stock Patchbay and Sequencer from 7abeff13487f99edf4a90ba75ce760a6afa2f92e. R95 handback at 70a0412859762f747ed94b5c57eeb0b1a0072282.
- USB Descriptors 025cbda2b3342d026c5265fe70be98e48a357437, r96 headers plus adapted live.hpp. Real mk2 09e8:004e and Sim f00d:0096 each require two cables both ways. Native USB operates when host is gated.
- Audio Buffers bd415ab266b6482bb2d41e90c43be4e5b069e98a, r97 speaker.hpp, weact.hpp and mono.pio. Digital uses the same ticket, fold and Panic logic with no peripheral calls. Even isolated hardware init drives GP20 and is excluded here.
- mMedia afd6c86643137193e262bf1ee7957ff1668a95de, r98 embedded bank and decoder. MIT notice in r99/LICENSE.TXT. DSP-VM 88f411f2a231d2ed08d03ff394392a928b08e122, r99/player.hpp and adapted music hooks. Four sampled attacks before strip FX, layered Reed, eight tuned drum families, synth fallback. No SD-only Halo in this build.
