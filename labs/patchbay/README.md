# miniMIDI · Patchbay

**Play C. Hear D, F♯ and A. Record just the C.** Select **Midnight Glass**, press **Play pattern**, then play the white keys with **A S D F**. Tap a lit pad to pull a cable. Select the name of a port to shape its sound.

[Browser workbench](http://localhost:8109/) · [Offline HTML](http://localhost:8109/Patchbay.html) · [Scope](SCOPE.md) · [Measurements and limits](docs/MEASUREMENTS.md)

**Offline builds for a later hardware session** · [Pico RP2040 UF2](artifacts/patchbay-pico-rp2040.uf2) · [Pico 2 RP2350 UF2](artifacts/patchbay-pico2-rp2350.uf2)

Both images have been cross-compiled and checked as files. No board has been accessed. The browser and PC use simulated devices throughout.

## Try a performance

| Scene | Move | Listen or look for |
| --- | --- | --- |
| Midnight Glass | Press Record, play and release C, then End take and Replay. Select P-85 and change the Recorder tap from Dry to FX. Record again. | The original take plays one note. The second plays the chord. The take remembers what arrived. |
| Room & echo | Start the pattern. Switch Listen between Monitor and USB 1 / 2. Open Audio and disconnect Mic from USB 1. | The room follows Synth 2. The mic and the echo live on USB 1. Pulling a cable leaves the old echo to decay. |
| Studio Kit | Start the pattern. Change snare delay. In Wiring, drag Room R to USB 4. In List, remove its old destination. | One kit feeds four mono channels. Show only slots for a two-row surface. Repatch Snare independently. |
| Stereo check | Start audio. Use Edit together to cross Clicks L and R, then Apply. Select Mono on L under Devices. | The low and high clicks swap sides. The unused right source keeps its wiring. |
| Seven events | Open Signal log and send the score. Compare 48 and 64 frames in Devices. | CC74 moves through 32, 96 and 48. Release precedes retrigger at frame 24. |
| Feedback | Play C. Find the +1 cable. Press Escape, repair the loop on either page and explicitly Resume. | Panic holds silence through edits. Disconnecting an automatic delay forgets queued music. A Return always delays one tick. |

On the MIDI page, add **P-85 → External**, then unplug that destination under Devices. Its pad pulses. Choosing Other device leaves the intended synth pending. A reconnect carries only new messages. **TDM send** has a simulated peer inbox. **Play Pico B** is an independent remote input. For audio, the simulated mic can loop the first eight seconds of a local file.

Choose a source or sink name to add, move, bypass or remove effects. Dry bypasses the source chain for a single cable. FX follows the chain. Source effects run once before splitting and sink effects once after merging. Splits and sums are explicit mono cables. A cable edit emits no release or fade. A held key can miss its release, just like a pulled MIDI lead. Panic and Resume are separate controls.

The browser remembers the last patch when local storage is available. The file buttons save and open JSON containing wiring, effects, device state, slots, pattern and sounds. Takes, uploaded samples and ringing tails stay in memory. **Sequence → Export pattern WAV** renders two passes and a second of spill using the selected listening pair at unity monitor level. It runs in a separate instance.

## Build and run

Run from `labs/patchbay`. Native development needs CMake 3.18+, a C++17 compiler and Ninja for the commands below.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
build/bench
build/patch-pc render midnight-glass.wav
build/patch-pc probe
build/patch-pc shell
```

The shell prints the commands. Try `ports`, `list`, `note 60 100`, `tick 1`, `note 60 0` and `tick 1`. Clock advancement is explicit. `clear` cuts the cables. `link 0 8` wires P-85 to Synth 1 and `link 14 24` connects that sound to the left monitor. `play` followed by `wav take.wav 8` renders the current rig. The full edit, callback and tick API is in [engine.hpp](include/patchbay/engine.hpp).

Use Emscripten on PATH or set `EMSDK`. The workbench needs Python 3 for bundling and serving. Leave the server running for the browser checks.

```sh
tools/web.sh
python3 -m http.server 8109 --bind 0.0.0.0 --directory dist
```

Open the [workbench](http://localhost:8109/) or copy `dist/Patchbay.html` anywhere and open it directly. The hosted version supports the existing `/minimidi/patchbay/` proxy prefix. AudioWorklet runs the same C++ renderer as the native app. Browsers without AudioWorklet on plain HTTP use a higher-latency main-thread fallback.

```sh
tools/check-wasm.sh
node tests/browser.cjs
```

The second command needs Node, Playwright and its Chromium installation. [Browser checks](tests/QA.md) observe the rendered samples through a virtual audio output. No Web MIDI, mic or USB permission is requested.

## Later, on a board

Rebuild the two images offline with the Pico SDK, Arm GCC, Ninja and picotool installed.

```sh
export PICO_SDK_PATH=/opt/pico-sdk
tools/pico.sh
```

When a hardware session is authorized, hold **BOOTSEL** while connecting the matching stock board over a USB data cable. Release it and copy its UF2 onto the mounted drive. Open the USB serial terminal at 115200. The [demo](pico/probe.cpp) injects a test pulse every second. Expect three synth notes (62, 66, 69), one dry message and simulated mono levels 500 and 250. The LED pulses on synth activity.

Press **m** to cut or restore the synth cable. The take stays connected. **f** toggles feedback. **p** engages Panic. Change the wiring while suspended, then press **r** to resume or **s** to trigger a fresh test. The terminal prints the peak routing time and late tick count. USB logging and scheduling can affect those counts. The probe uses no external synth or audio converter.

## Lineage and boundaries

Jill’s [miniMIDI virtual cable pairs](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md#L5-L15) inspired the Return pairs. The original USB MIDI code preserved cable identity. Its message handler was unfinished. The new portable engine keeps identity but leaves packet decoding to adapters. GridPico’s `core/midi/patch_graph.c` and `api/local-router.md` at `2fa07061ca184bee3b4c56f3320a6d7efc78adb0` informed the bounded routing table, pending connections and deliberate feedback. These are new implementations.

Only [engine.cpp](src/engine.cpp) and its header are required for routing. [Studio](src/studio.cpp) supplies test voices, effects, a player and a recorder for the PC and browser. They stand in for the [other labs](../ORCHESTRATION.md). Device drivers, production VM programs, physical surfaces, SD installation, cross-core scheduling and board output protection remain separate work.
