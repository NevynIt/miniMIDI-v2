# miniMIDI · Patchbay

Choose **Enable sound** once. Labs on the same site remember it and wait for your next interaction to play. **Mute sound** silences previews across open tabs immediately while the performance and your edits continue. With storage blocked, the choice lasts on the current page. The miniMIDI mark returns to the Labs menu.

**Reflections** · [Play only the echoes](https://ai.dweomyr.it/minimidi/patchbay/r130/) · [Offline page](web/r130/index.html) · [R130 results](r130/README.md) · [R123 preset](r130/HANDOFF.md)

Choose **Octave answer → Play**. Reed leaves a higher voice ringing in the break. Try **Hidden Halo**, switch from **Stereo** to **Mono**, then delay the right channel by one frame to catch the leak.

**Still playing** · [Play the cable test](https://ai.dweomyr.it/minimidi/patchbay/r100/) · [Offline page](web/r100/index.html) · [R100 rehearsal](r100/README.md) · [Integration](r100/HANDOFF.md)

Select **Unplug APC** and press **Play phrase**. Two players share a D4. Watch the green note outlast the purple one when the keyboard leaves. Compare **Old reset** and **Shift + Stop**, then **Try Record**.

**Room for four** · [Play the quartet](https://ai.dweomyr.it/minimidi/patchbay/r117/) · [Offline page](web/r117/index.html) · [R117 rehearsal](r117/README.md) · [Integration](r117/HANDOFF.md)

Press **Play tour**. One chord grows an octave, a room and a bell answer. Pick **Double**, wait for the beat, then press **Try change** with Charlie silent. The octave keeps playing and the new patch waits for another try.

**First Keys** · [Try the routing lab](https://ai.dweomyr.it/minimidi/patchbay/r87/) · [Offline page](web/r87/index.html) · [R87 evidence and R32 replay](r87/README.md)

Hold **A** and **L** for two C4s. Pull one keyboard and hear the other keep playing. Run the cable test, then alternate **Studio Zero** and **Lost releases** to hear what happens when note-off and pedal-up go missing.

**The missing note-off** · [Play the A/B comparison](https://ai.dweomyr.it/minimidi/patchbay/r77/) · [Offline page](web/r77/index.html) · [R77 evidence and R60 replay](r77/README.md)

Press **A** to hear the stuck C4, then **B** for the same phrase with ordered delivery. Slide the release earlier or later to find the limit.

**Unison** · [Play on Labs](https://ai.dweomyr.it/minimidi/patchbay/r75/) · [Offline instrument](web/r75/index.html) · [R75 results and R60 replay](r75/README.md)

Hold both C4s. Switch PC 1 from USB to TDM and release either player. The other voice keeps singing. Try **Out of order** to hear how a pedal message can leave a note stuck.

**Night Ferry** · [Play in a browser](https://nevynit.github.io/miniMIDI-v2/patchbay/artifacts/Night-Ferry.html) · [Download the offline instrument](artifacts/Night-Ferry.html) · [Hear 16 seconds](artifacts/night-ferry.mp3)

**Board downloads** · [Pico RP2040 UF2](artifacts/patchbay-pico-rp2040.uf2) · [Pico 2 RP2350 UF2](artifacts/patchbay-pico2-rp2350.uf2) · [Setup](#night-ferry-on-a-board)

Press **Play**. Every two bars the same band changes its wiring. In **Fog bank**, the bells reach you only through the echo. Tap **Bells → Left** to hear the original. Try **Round trip**, pull the purple **+1** cable and listen to the repeats shorten. Press **Tour** to let the scenes change again.

Play along with **A S D F** and **J K L**. **Stop** pauses the score and lets the tails ring. **Escape** latches Panic so you can rewire in silence. **Resume** brings the band back. The offline edition runs the Fixed16 player locally. **Load loop** supplies Playback L and R from a file. MIDI A and B show the last note and count.

## Patchbay workbench

[Browser workbench](https://nevynit.github.io/miniMIDI-v2/patchbay/) · [Offline HTML](https://nevynit.github.io/miniMIDI-v2/patchbay/Patchbay.html) · [Scope](SCOPE.md) · [Measurements and limits](docs/MEASUREMENTS.md)

**Play C. Hear D, F♯ and A. Record just the C.** Select **Midnight Glass**, press **Play pattern**, then play the white keys with **A S D F**. Tap a lit pad to pull a cable. Select the name of a port to shape its sound. This larger workbench uses simulated ports.

## Try a performance

| Scene | Move | Listen or look for |
| --- | --- | --- |
| Midnight Glass | Press Record, play and release C, then End take and Replay. Select P-85 and change the Recorder tap from Dry to FX. Record again. | The original take plays one note. The second plays the chord. The take remembers what arrived. |
| Room & echo | Start the pattern. Switch Listen between Monitor and USB 1 / 2. Open Audio and disconnect Mic from USB 1. | The room follows Synth 2. The mic and the echo live on USB 1. Pulling a cable leaves the old echo to decay. |
| Studio Kit | Start the pattern. Change snare delay. In Wiring, drag Room R to USB 4. In List, remove its old destination. | One kit feeds four mono channels. Show only slots for a two-row surface. Repatch Snare independently. |
| Stereo check | Enable sound. Use Edit together to cross Clicks L and R, then Apply. Select Mono on L under Devices. | The low and high clicks swap sides. The unused right source keeps its wiring. |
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
node tests/sound.cjs
node tests/ferry-browser.cjs
```

The [browser checks](tests/QA.md) need Node, Playwright and Chromium. They measure rendered samples at a silent output. No Web MIDI, mic or USB permission is requested. To check the onboard HTML with mock devices and the native player, run `node tests/ferry-page.cjs --source`. The usual test without that flag also compares both rebuilt disk images.

## Night Ferry on a board

1. Hold **BOOTSEL** while connecting a stock Pico or Pico 2 over a USB data cable. Release it and copy the matching UF2 above onto the mounted drive. This replaces the existing firmware.
2. The board starts the eight-bar loop on power-up. Its LED marks the beat. Monitor **miniMIDI Night Ferry** stereo USB capture at 48 kHz in a DAW. Start at low volume and keep host monitoring off the board’s playback inputs.
3. Open **START.HTM** on the read-only **FERRY** drive in desktop Chrome or Edge. **Connect Pico** opens the serial controls. For browser monitoring, **Listen** requests permission to find audio devices. Choose the board and separate headphones, then **Monitor**. Use a DAW if the browser cannot identify the device.
4. Click **Crossing**, play a few keys and **Swap L / R**. Close the page. The board keeps playing with your edits until power-off. A serial terminal can also control it with the [command guide](pico/GUIDE.TXT).

The [player](pico/player.cpp) runs the full Patchbay engine with 36 MIDI and 21 audio switches. USB provides two MIDI ports each way and stereo capture and playback. Cable edits affect future messages. An external instrument may miss a release. Panic also requests All Sound Off on used host MIDI channels. The [four voices and score](pico/ferry.cpp) are demo fixtures.

**Build checks only.** Both UF2 families and their embedded disk contents passed offline checks. The [measured results](docs/MEASUREMENTS.md#night-ferry) cover native and browser audio. USB enumeration, sustained playback and timing on physical boards remain unverified.

### Rebuild and verify

Use the native and WebAssembly builds above. Keep the adjacent USB lab in this checkout. The board build uses the Pico SDK, Arm GCC, a host C++ compiler, Python 3, Ninja and picotool. FFmpeg is only for the MP3.

```sh
export PICO_SDK_PATH=/opt/pico-sdk
tools/pico.sh
build/ferry build/night-ferry.wav
ffmpeg -y -i build/night-ferry.wav -metadata title="Night Ferry" -metadata artist="miniMIDI Patchbay" -codec:a libmp3lame -b:a 192k artifacts/night-ferry.mp3
tools/web.sh
node tests/ferry-page.cjs
node tests/ferry-browser.cjs
node ensemble/check.cjs
```

### Ensemble

The [combined demo contribution](ensemble/HANDOFF.md) is a separate page for the USB integrator’s shell. It routes Keys A/B and eight sequencer tracks to five MIDI destinations. Six mono sources feed two audio outputs. **Echo answers** separates the dry pair from the shared return. **Cloud room** leaves the synth sends open with dry cables removed.

## Lineage and boundaries

Jill’s [miniMIDI virtual cable pairs](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md#L5-L15) inspired the Return pairs. The original USB MIDI code preserved cable identity. Its message handler was unfinished. The new portable engine keeps identity but leaves packet decoding to adapters. GridPico’s `core/midi/patch_graph.c` and `api/local-router.md` at `2fa07061ca184bee3b4c56f3320a6d7efc78adb0` informed the bounded routing table, pending connections and deliberate feedback. These are new implementations.

Only [engine.cpp](src/engine.cpp) and its header are required for routing. [Studio](src/studio.cpp) supplies test voices, effects, a player and a recorder for the PC and browser. Night Ferry reuses the [USB lab](../usb-descriptors/README.md) profile generator, command parser, stream clocks, queues, TinyUSB callbacks and read-only drive. [The build adapter](pico/usb.py) extracts the descriptor and audio callbacks at build time. Its source markers depend on that lab’s layout. Production VM programs, physical surfaces, SD installation and board output protection remain separate work.
