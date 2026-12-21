# APC Live R101 · Alpha digital player

[WeAct RP2350B, R95 restrictions](../artifacts/APC-Live-R101-weact_r80.uf2) · Offline build for the assigned panel operator only. **Keep the older APC-Live-weact_r80 image off R9.** That preview starts the unverified hub and uses the old pin layout.

From `labs/apc-emulator` run `bash r101/test.sh`, `bash r101/build.sh`, then `python3 r101/check.py`. The output is `build/r101/safe/apc_live.{elf,bin,uf2}`. Use Pico SDK in /opt/pico-sdk, Arm GNU, CMake, Ninja, Node, Python 3 and Emscripten in /opt/emsdk. The build reuses the APC USB source cache or extracts the pinned TinyUSB and Pico-PIO-USB objects from `PROBE_CACHE`. There is no flash or device discovery step.

## Historical R101 baseline

Use the [R105 play card and installed image](../r105/README.md) for Alpha. Physical tests of the following original baseline measured a 3,314 µs block against 1,000 µs.

Use only under the current bench handback and assignment. R95 left GP18–21 released, local I²S, host and SD disabled. This player never initializes them. The default profile uses only native USB device, RAM and flash. No microphone, GP22, boot song, local sound or autoplay. The read-only drive's START.HTM opens the independent original browser synth. It does not control the board.

1. For the authorized operator, verify Alpha and load the specific R101 UF2 via its native ROM route. Leave speakers and monitoring off. The CDC console accepts uppercase commands terminated by LF. Send `INFO`. After startup expect `host=0 speaker=0 audio_oe=0 sd=0`, `bank=flash playing=0 panic=0`, master 83 and an increasing render counter. The four output-enable bits are GP18 through 21, least significant first. Any unexpected output is a stop condition.
2. Open the computer's native stereo 48 kHz PCM16 input for a digital check. It carries the post-master player, with PC playback discarded. Send `SHOW` once from stopped. The same 16-second score can start from Shift + Record on panel cable 1. It runs locally on Alpha without a USB clock, finishes stopped, and never clears Panic. This is a rehearsal on the current song, so reboot into factory state for comparison. It selects 120 BPM. K8 and Stop remain live. Run `STATS` after 16 seconds and look for frame 768000, takes 1, hits 109, mono peak 13972 and zero drops and rails from a fresh factory run. Check actual gaps, USB losses and worst block. Numerical references are offline expectations.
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

## Results and release checks

[Play the 16-second rehearsal](https://ai.dweomyr.it/minimidi/apc-emulator/r101/) in the browser. Enable sound, choose **Rehearse 16 s** and watch the chord and pedal in bar two. Once stopped, switch to **Synth only** and repeat. The browser runs the same C++ core with a simulated USB source. No devices are opened. The display counts flash hits since page load. The full labelled APC Live demo and the firmware drive retain their original synth.

| Check | Offline result |
| --- | --- |
| [Factory take](results/test.txt) | 768,000 frames, 109 flash strikes, no musical drops, no samples at the rails. Stereo peak 14,113. Mono meter peak 13,972. Final silence. |
| [Browser parity](results/parity.txt) | Same PCM16LE stereo CRC32 per bar and full take as native, `2e57a821`. Synth alone gives `8b590b8b`. The untrimmed digital R97 fold gives `e9038ef5`. |
| Release and panic | A detach during sequenced D4 kept the band. Shift + Record owns its local chord even after a previously played keyboard disconnects. Real-controller and simulator fixtures received 165 modelled lamp writes across three paints. A deliberate full-lane drop still latched Panic. Two stalled DMA banks were discarded and 1,000 busy polls could not rearm the speaker model. |
| [WeAct link](results/check.txt) | Default image 456,676 bytes. Static SRAM up to the end of BSS 237,824 bytes, including the 12 KiB core 1 stack. Gap to heap limit 286,464 bytes before allocations. No external PSRAM. All four combinations cross-linked. |
| [Browser controls](browser.cjs) | Muted Chromium on the lab server verified initial silence, opt-in and immediate mute, chord and sustain display, keyboard, K8, touch, Panic, restart, mobile width and keyboard navigation home. |

From `labs/apc-emulator` run the following for the full check. Use the existing lab server or `make serve` on port 8103 for the browser checks. The builds use only local tools and files.

```sh
bash r101/test.sh
bash r101/build.sh matrix
python3 r101/check.py safe link-host link-speaker link-both
cmp build/r101/safe/apc_live.uf2 artifacts/APC-Live-R101-weact_r80.uf2
make r101-web
node r101/parity.cjs
node r101/browser.cjs
make check
make check-live
```

The matrix sets `R101_HOST` and `R101_SPEAKER` independently in separate build directories. The three `link-*` outputs exist for the linker test only. Keep them off the panel. Only the safe UF2 is committed. SPI and SD are absent throughout. A later cleared speaker trial would need an assigned operator. In the speaker link test only, Play primes R97 with zeros, the monitor is divided by 1024 and the core 0 timeout requests Panic after one second. A fresh SHOW alone never arms that path.

The native tests use both ASan/UBSan and an optimized build. The release checker reconstructs UF2 blocks against the linked image, inspects the R95 profile, native USB initialization, watchdog and ROM symbols, and checks the heap margin. Actual pin directions, USB enumeration and cadence, worst-case render time against the 1 ms deadline, watchdog recovery, real key presses, lights and acoustics all remain physical checks. Bytes in flight to a USB host cannot be recalled by Panic. The firmware clears pending audio and rejects queued frames from an older epoch.
