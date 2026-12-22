# Switchback · miniMIDI Audio Buffers

[Listen in Labs](https://ai.dweomyr.it/minimidi/audio-buffers/) · [Pico • RP2040 UF2](artifacts/switchback-pico.uf2) · [Pico 2 • RP2350 Arm UF2](artifacts/switchback-pico2.uf2) · [Measurements and traces](docs/results/README.md)

**R109** · [Stop a board on the wired R9 replay](https://ai.dweomyr.it/minimidi/audio-buffers/?v=R109#r109) · [Measured phase, deadlines and R122/R123 handoff](r109/README.md)

**R120** · [Solo the R9 rack and stereo bridge](https://ai.dweomyr.it/minimidi/audio-buffers/?v=R120#r120) · [Offline results](r120/README.md) · [Fixed slot map](r120/MAP.md) · [R109 fixtures](r120/PANEL.md)

**R97** · [Compare APC Live speaker replays](https://ai.dweomyr.it/minimidi/audio-buffers/?v=R97#r97) · [Mono output, Panic and offline handoff](r97/README.md)

**R81** · [Allocate PCM16 channels on a single wire](https://ai.dweomyr.it/minimidi/audio-buffers/?v=R81A#r81) · [16-bit sync, gap tests and retests](r81/STREAM.md) · [Short captures](r81/README.md)

**R39** · [Step through the three writers on GP4](https://ai.dweomyr.it/minimidi/audio-buffers/?v=R39#r39) · [Release checks, captures and limits](r39/README.md)

**R42** · [Compare firmware transfers and replay faults](https://ai.dweomyr.it/minimidi/audio-buffers/?v=R42#r42) · [Measured update, rollback and R44 handoff](r42/README.md)

**R72** · [Inspect all six YD handoffs on the pins](https://ai.dweomyr.it/minimidi/audio-buffers/#r72) · [Physical traces, timing and limits](r72/README.md)

**R71** · [Rotate a synthetic logic analyser](https://ai.dweomyr.it/minimidi/audio-buffers/#r71) · [Offline tests and R72 handoff](r71/README.md)

**R67** · [Inspect frame 32768 on the live bench replay](https://ai.dweomyr.it/minimidi/audio-buffers/#r67) · [Ownership changes, sync and automatic release](r67/README.md)

**R37** · [Explore the three-wire rehearsal in Labs](https://ai.dweomyr.it/minimidi/audio-buffers/#r37) · [Measurements and replay](r37/README.md) · [Channel assignments](r37/results/maps.csv)

**R15** · [Hear the queue comparison in Labs](https://ai.dweomyr.it/minimidi/audio-buffers/tape.html) · [Offline tape machine](r15/README.md) · [DSP access assumptions](r15/ACCESS.md) · [Compare the queues](r15/results/tape.html)

**R02 played a five-second phrase on three physical YD-RP2040 boards.** A scheduled 24 notes. B synthesized them. C sent a direct copy and a mix with a 250 ms repeat. A captured those returns alongside B’s dry sound and sent them to the PC over USB. Both speakers stayed off during these runs.

The workbench and tape comparison remember **Enable sound** or **Mute sound** across Labs on the same site. Playback always waits for Play. Muting cuts sound immediately in open tabs. If the browser blocks storage, the choice applies to the current page. R02, R37, R97 and R120 play rendered audio. The other views turn selected timings, writer assignments, faults and queue misses into short musical phrases. Each Play button explains what its notes represent.

In the listening bench, press **Hear +1 under load**, then **Hear +2 under load**. Select Dry, Bypass or Echo to solo a track. The red marks locate missed transmissions. Click the timeline to seek or use the arrow keys. WAV exports the selected mono track. Playback runs the C++ model in WebAssembly. It reproduces both the clean and damaged USB samples. The measurements below the waveforms come from the physical runs.

## Try a single board

Use the matching **stock, non-W** board link above. Hold BOOTSEL while connecting a USB data cable, then release the button. Copy the UF2 to the mounted drive. This replaces the program on that board. Select **miniMIDI Switchback** as a stereo recording input in a 48 kHz audio application. Start recording. The phrase repeats every five seconds, with B’s dry signal on the left and C’s echo mix on the right. Solo the right channel to hear the return alone. The stock demo simulates all three peers on one board. No extra wiring, memory, SD card or host program is required.

Both UF2s passed build and target checks. The physical experiment used a different, identity-locked four-channel fixture. The two stock demos still need a USB listening check on their own boards.

## Why +2

One time slot carries 32 frames at 48 kHz. That gives each mono PCM16 track **64 bytes every ⅔ ms**. While slot 100 is in flight, the newest complete input is 99. With +2, B and C each prepare 102. One processing step spans three slots, so a note reaches B’s dry lane after 2 ms and C’s return after 4 ms. This measures positions on the shared audio timeline. A computer can buffer the returned samples for longer.

All 12 normal takes matched the local render. Extending 62 synth jobs to at least 860 µs per take gave 62 misses at +1 and none at +2 or +3, in three takes per setting. **+2 is the smallest tested lead that covered this load.** The extra slot buys time for occasional long computations. Sustainable work still has to fit 1,500 slots per second. See [the decision](docs/adr/0013-use-two-slots-for-r02.md) and [the separate speaker timing check](docs/results/README.md#acoustic-return).

## Reproduce offline

Run from `labs/audio-buffers` in the lab checkout. The native checks use C++17, GCC sanitizers, Python 3 and NumPy. They need no connected hardware.

```sh
./tests/check.sh
python3 host/compare.py --lead 2 --out build/model-2
build/render 1 --stress > build/missed.s16le
python3 host/compare.py --lead 1 --capture build/missed.s16le --out build/missed
```

The second comparison intentionally reports a mismatch with the clean +1 render. Four-channel raw data contains a diagnostic marker. Use the three extracted mono WAVs for listening. The [trace format](docs/results/README.md#replay-a-take) describes the channels and tags.

To build the workbench, use Emscripten 3.1.64 and Node. The packer embeds the two licensed fonts from the Sequencer checkout. Open `build/Switchback.html` directly or run the final command to serve the five allowlisted files.

```sh
source /opt/emsdk/emsdk_env.sh
./build-web.sh
python3 host/site.py serve
```

The service listens on port 8104. It has no board or recording controls. With the service running, the Labs browser check is `PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python tests/browser.py`. Run the same command with `tests/sound_browser.py` to check the generated audio, mute and navigation in muted Chromium. The top-left mark links back to Labs. The build compares WASM with the 21 physical capture digests. The browser check exercises playback, seeking, track selection, changing workloads, export and navigation.

To rebuild the UF2s, use CMake, Ninja, Arm GNU 12.2, Pico SDK 2.1.1 at `bddd20f` and its TinyUSB checkout at `86ad6e5`.

```sh
export PICO_SDK_PATH=/opt/pico-sdk
./build-pico.sh pico
./build-pico.sh pico2
./tests/check.sh
```

## Where things live

| Responsibility | Source |
|---|---|
| PCM tracks, fixed test score, instrument, echo | [music.hpp](src/music.hpp) |
| Lane words, channel map, short MIDI, receipt tags, checks | [wire.hpp](src/wire.hpp) |
| Completed inputs, future outputs, simulated peers, USB read cursor | [engine.hpp](src/engine.hpp) |
| Contiguous comparison render and replay of missed sends | [render.cpp](src/render.cpp) |
| Physical TDM and USB adapters | [bus.cpp](firmware/bus.cpp), [usb.cpp](firmware/usb.cpp) |
| Local bench operator and decoder | [rig.py](host/rig.py), [take.py](host/take.py), [compare.py](host/compare.py) |

This round uses a fixed assignment and a small native instrument. The score, synth and routing are fixtures for Sequencer, DSP-VM and Patchbay. Audio Buffers owns time slots, tracks, packing, physical transport and adapter timing. Stack Boot owns discovery and assignment. Object Store owns storage. The [architecture interview](INTERVIEW.md), [glossary](GLOSSARY.md) and [full lab brief](BRIEF.md) cover the larger design. Dynamic discovery, bulk traffic, buffered merging, stack-wide Panic/Resume, recovery during a performance and long recording remain separate work.

The time-indexed tracks start from [Jill’s original DSP and USB work](docs/adr/0011-keep-wire-slot-numbers.md#one-slot-in-flight). R02 separates the musical rings from packed hardware transfers, reuses [Probe Hub’s PIO programs](../probe-hub/experiments/transport.pio), adapts [USB Descriptors’ TinyUSB callbacks](../usb-descriptors/firmware/device.cpp) and reuses the [dated acoustic fixture](host/build_lag.py). See [firmware notices](artifacts/NOTICES.txt).
