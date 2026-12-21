# miniMIDI Virtual Rig

[Open the rig locally](http://127.0.0.1:8106/) · [Hear a performance](docs/performance.wav) · [Original three-tab demo](R10.md) · [Integration checks](docs/integration.md)

Open the APC Key 25, Sequencer, Patchbay, Mixer and individual DSP players as separate tabs. Use the same browser profile and origin for all of them. The workbench runs entirely in the browser. All scripts, fonts, instruments and audio processing are local.

[Open Patch views on Labs](https://ai.dweomyr.it/minimidi/virtual-rig/r89/) to follow the same MIDI and audio cables in Banks, Matrix and Bundles. Leave C3 held, add the sixth synth and try removing just Ember R from Main R. This silent experiment runs in its own tab and leaves the performance rig alone. [R89 tests and build](r89/README.md)

[Open MIDI room on Labs](https://ai.dweomyr.it/minimidi/virtual-rig/r11/) to play with up to three other signed-in people. Keep the session open, use **Copy surface link** to invite them and choose **Listen** on each device that should play. Each new visit through the plain link creates a separate room. This demo has its own sequencer, triangle synth and APCs. [Hosting and offline instructions](r11/README.md)

[Open Frame rehearsal on Labs](https://ai.dweomyr.it/minimidi/virtual-rig/r48/) to replay R37 in WASM. Try a lost frame, two computers playing the same note, or Panic during a route change. The silent page exports digital tracks and note ownership. [R48 results and R63 comparison](r48/README.md)

For a silent, disconnected three-board model, use [R21 · Stack rehearsal](r21/README.md). Its standalone HTML includes the WASM engines, retained comparisons and fault controls.

## Play a first set

1. Open **Mixer** and choose **Start audio**. Keep the Mixer tab open. Start at a comfortable listening level.
2. Open **Sequencer** and press **Play**. After Hours starts with drums on Night Train, bass and pluck on Twin Pluck, and pad and lead on Glass Tide. Open **Patchbay** to follow the notes and meters.
3. On **Rig**, click **Ensemble** in Add a player. Its editor opens in a new tab. The same numbered player appears as a MIDI destination, a mono audio source and a mixer strip. Click **Pad** in the editor to layer it with Glass Tide. Click **Send X** in Patchbay to add echo. Use **Wiring** to drag cables or select a source and destination in turn.
4. Open **APC Key 25**, focus the keybed and hold Q E T. The starter pluck and your new player hear the chord. Try **Strum** as a fifth player. Its two inputs let you hold pitches with the keys and strike them with pads or the kick track.
5. On Mixer choose **Record mix**, then **Stop recording** and **Save WAV**. The take includes the actual effects, faders, pans and master at 48 kHz, stereo, 16-bit. A take stops at two minutes. Finish and save it before moving audio or closing Mixer.

**Listen here** moves the one stereo renderer to a different tab. It starts fresh voices and effects on the new clock. Closing the audio tab stops sound. Choose Start audio in a remaining tab to continue. Closing a player editor leaves the instrument in the rack. Use × or Remove player to free a strip. Reopening its name or reloading the editor keeps the same instance.

**Stop** stops new sequencer steps and lets committed releases and tails finish. **Panic** clears voices, pending audio and effects and blocks new musical traffic until **Resume**. You can still change patches while paused.

## APC controls

| Mode | What to try |
| --- | --- |
| Play | Pads repeat kick, clap, hats and rim. The top row follows track activity. The five scene buttons recall A–E. K1–5 control the players, K6–7 the returns and K8 the master. |
| Patchbay | Tap a row and player intersection to add or remove a MIDI cable. Switch banks with 1–5 and 6–10. Keys → Record controls the separate recording cable. |
| Steps | Select a track on the top row. Tap a step to add or erase. Hold a step and play a key to set pitch and velocity. Shift-tap selects a step without erasing. |
| Lanes | Edit four tracks and eight steps together. The bottom row switches banks and mutes lanes. |
| Patterns | Launch individual patterns and mute tracks. Shift shows slots 5–8. While playing, launches wait for the next bar. |
| Mixer and Sends | Tap level presets, mute strips or switch L/R/X/Y sends. Shift changes the first seven encoders to pan. |

Open the Sequencer tab for pattern editing, recording and transport. All edit pages use the same score. A key captured by a held step belongs to that edit. In Play mode, Record starts or finishes overdub on the track selected in Sequencer. In the other modes it uses the surface track. The APC edits the first 16 steps of the current pattern and leaves recorded takes intact. Use Sequencer for longer patterns, detailed editing, undo and saving or loading score files.

## Sounds and patching

| Program | Sound or behavior |
| --- | --- |
| Twin Pluck | Six paired oscillators with a bright attack |
| Glass Tide | Six FM voices with ratio, depth and tail |
| Prism | Two five-operator FM tines with shared modulation |
| Ensemble | Six voices with shared tremolo |
| Duo | Two sine voices with a four-stage envelope |
| Harmony | Chord processor feeding FM chimes |
| Split | Three voices below C4 and three above |
| Crown | Picks the highest attack in each block |
| Strum | Keys and melodic tracks hold pitches. Pads and percussion tracks strike them. |
| Night Train | Kick, clap, hats and rim |

Studio has **five simultaneous player strips**, with three preloaded. Choose the same sound twice for independent instances. Changing a program keeps its cables and mixer settings. The master and strip controls go from 0 to 127 with unity at 100. X and Y each have Off, Echo, Reverb and Drive. X can feed Y. Solo a return to hear its wet signal alone.

The browser session lasts until the last rig tab closes. The Sequencer file contains its score and performance history. Rack wiring, sound selections and mixer settings live in the shared session. A second Sequencer tab waits for the current editor to leave and has its own score.

## Run or rebuild

In the Labs checkout use GNU Make, CMake, Ninja, a C++20 compiler, Python 3, Emscripten and Node 22 with Playwright or ws. The Labs image provides these. For another installation, put `em++` on PATH or set `EMS` to the Emscripten directory.

```sh
cd labs/virtual-rig
make -j2 assets
make serve
```

Use one server on port 8106. The Node process serves the workbench, original demo and WebSocket room together. It loads a snapshot at startup. Rebuild and restart it to serve updated files when no one is playing. Open the [local workbench](http://127.0.0.1:8106/) or use the authenticated Labs path `/minimidi/virtual-rig/`. Use localhost or HTTPS with a browser supporting module SharedWorker, AudioWorklet and WebAssembly. File URLs cannot share the worker. The top-left miniMIDI link returns to the hosted Labs index at `/minimidi`.

`make bundle` creates `build/virtual-rig.zip` with prebuilt assets, licenses and localhost instructions. The archive runs without a compiler or internet connection. With the server running, use `make check` for the integrated workbench and `make legacy` for the original R10 experiment at [three/](http://127.0.0.1:8106/three/).
