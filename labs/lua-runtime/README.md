# miniMIDI · Lua studio

**Run Atlas, close Lua, keep playing.** Atlas builds 1,024 samples in Lua, packs them into 2,048 bytes, installs a 32-step pattern and selects the DSP VM's Echo. The native instrument keeps playing. MIDI CC 74 controls feedback and CC 1 controls the mix with the interpreter gone.

```text
USB CDC  ─ native prompt ─ [private Lua] ─┐
UART 0   ─ native prompt ─ [private Lua] ─┼─ shared instrument ─ 48 kHz audio
UART 1   ─ native prompt ─ [private Lua] ─┘     ↑            ↑
   ↳ or binary messages                saved settings   native MIDI
                  source folders ← injected provider
```

## Snapshot or macro?

[Compare the R93 pads](/minimidi/lua-runtime/r93.html) · [Test results and build](r93/README.md)

Two players hold C4. Choose **Studio takeover**, then step forward to see how another surface can change the outcome. Record your own route changes and inspect the Lua each pad uses. Playback is silent.

## Swap Atlas controls while holding a note

[Open R86 on the lab server](/minimidi/lua-runtime/r86.html) · [Results and replay](r86/README.md)

Press **Run rescue** to see a runaway Space callback stop while Voice keeps working. Edit either page, switch back to native controls and watch the Lua heap return to zero. This page sends samples only to a display in memory.

## USB and UART on YD A

[Open the R43 bench log](/minimidi/lua-runtime/r43.html) · [Try a silent take](/minimidi/lua-runtime/r69.html#take) · [Serial transcript](r43/results/transcript.txt) · [Studio and R44 handoff](r43/README.md)

USB CDC and UART0 returned 128 of 128 checked replies on a 125 MHz RP2040. Both shells exited while the shared sequencer kept recording. The native prompt reported zero Lua heap, stack and contexts. UART1 remains simulated until R56.

## Three-console rehearsal

[Open R69 on the lab server](/minimidi/lua-runtime/r69.html) or [rebuild and replay locally](r69/README.md). Try three private values and change a shared R47 recording setting. The rehearsal is silent and uses no devices.

## Hardware duet

[**Tide**](tide/README.md) runs its own Lua score on Pico and Pico 2 with a stereo Fixed16 DSP VM. Run `make tide` for both standalone UF2s and the native audio preview. The [Ensemble handoff](ensemble/HANDOFF.md) contains the separate combined-build contribution.

## Play it

[Open Lua studio](https://nevynit.github.io/miniMIDI-v2/lua-runtime/) or open `dist/index.html` locally. The distributed page includes WebAssembly, Lua 5.4.8, the C++ instrument, the DSP VM and the examples. It works offline. From source, run `make serve` and open [the studio](http://127.0.0.1:8108).

For a guided eight-second performance, choose **Trace → Play Atlas**. It turns on audio, runs the three consoles and releases all three. The native pattern keeps playing. Edit the take or press **Panic** to stop the sound.

1. Switch **Audio** on. Select **atlas.lua** and click **Run**. Look for **Lua dormant** and **0 B** with a voice playing. Move Feedback. Use **View output** to see the processed signal.
2. On USB CDC, click **Open Lua** and enter `x=74`. On UART 0 open Lua and enter `?x`. That shell prints `nil`. Enter `mm.dsp.set("feedback",0.85)` there. Back on USB, try `?mm.dsp.get("feedback")` and `?x`. The sound is shared. The variables are private.
3. **Trace → Run three shells** starts from the current settings, loads all three shells, runs an infinite loop on one, reads another and closes them. Edit the recorded inputs and replay. **Panic** silences notes, patterns and effects. **Close shells** also ends background jobs.
4. In **Binary lab**, pack the Note packet. Change byte 3 to `40` hex, then unpack. The first key moves from 60 to 64. Use another read format and offset to inspect the same bytes differently.
5. In **Files & bindings**, save or recall settings, export a portable image or install an existing one. Save the editor to `/sd/boot.lua` and choose **Restart & boot**. Export files to keep them across page reloads.

The three browser ports are simulations. On Linux, `build/console --pty` provides stdin/stdout plus two simultaneous raw pseudo-terminals. The terminal runs the synth and discards live samples. Use `--wav` for audio files. The [RP2040 probe](pico/README.md) is cross-built and its core has run in Arm emulation. Physical measurements await assignment of the shared bench.

## Build and reproduce

Use the lab directory. Dependencies are CMake 3.20+, Ninja, Make, Python 3 and a C++20 toolchain. The build checks and extracts the included upstream Lua archive. No sibling checkout is needed. The web build uses Emscripten. Browser tests also need Node.js and Python Playwright with Chromium installed. Set `EMS` and `PLAYWRIGHT_PYTHON` to local paths as needed.

```sh
make test                          # Native tests plus two PTYs on Linux
make web                           # Standalone dist/index.html
make check                         # Native, WASM, independent byte fixtures and UI
make sanitize                      # ASan and UBSan
make bench                         # Enabled and omitted builds, audio and service timing
make pico                          # Build only, Pico SDK with TinyUSB and Arm GNU tools
```

```sh
build/console --cmd 'boot /flash/atlas.lua' --cmd status --export atlas.mml --wav atlas.wav 10
build-off/console --image atlas.mml --wav encore.wav 10
cmp atlas.wav encore.wav
build/console --pty
```

`make bench` or `make baseline` creates `build-off`. Both desktop builds support the same DSP VM effects. The Pico probe currently accepts dry settings only. Use `orbit.lua` for a portable dry sound.

## What stays alive

A console starts in native code. `run` and `eval` create a temporary interpreter. `lua` keeps a workspace until `exit`, interrupt, confirmed disconnect or an optional idle timeout. `start` explicitly opts into background work. The native synthesizer owns waveform, tuning, velocity, pattern, routing, controls and configuration records. No Lua entry point runs in the sample loop. Live writes take effect in order and survive subsequent errors.

Closing the last workspace returns its requested heap, job records and the probe's shared interpreter stack to the allocator. Audio can take the entire configured budget. Another shell can then be refused while `status`, `delay 0` and `panic` remain native. The [measurements](docs/results.md) distinguish this budget from total RAM, allocator overhead and the always-present console. The Pico linker comparison found **384 additional static bytes** with Lua included.

The source provider supplies the directory tree and both startup paths. The example provider exposes embedded examples under `/flash` and temporary files under `/sd`. There are no physical storage drivers. The provider can replace the whole namespace.

## Read further

- [Console, module API, formats and source interface](docs/guide.md)
- [Measured resource costs and limits](docs/results.md) and [RP2040 probe](pico/README.md)
- [Brief](BRIEF.md), [agreed scope](SCOPE.md), [terms](GLOSSARY.md) and [decisions](docs/adr/)
- [Original sources and credits](NOTICE.md) and [workbench checks](tests/QA.md)
