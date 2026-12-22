# miniMIDI Virtual Rig

[Open the rig locally](http://127.0.0.1:8106/) · [Hear a performance](docs/performance.wav) · [Original three-tab demo](R10.md) · [Integration checks](docs/integration.md)

Open the APC Key 25, Sequencer, Patchbay, Mixer and individual DSP players as separate tabs. Use the same browser profile and origin for all of them. The workbench runs entirely in the browser. All scripts, fonts, instruments and audio processing are local.

## Hear an example

Choose **Enable sound** once. Labs pages in the same browser profile and origin remember that choice. Each page opens silently. If the header already says **Mute sound**, play a key, press Preview or use the controls below. Muting cuts sound immediately across those tabs, including queued notes and effect tails. When the browser blocks storage the choice lasts only for this page. No microphone or physical MIDI permission is needed.

| Page | What to play |
| --- | --- |
| [Virtual Rig](https://ai.dweomyr.it/minimidi/virtual-rig/) · APC · Sequencer · Patchbay · Mixer · Players | **Preview** plays the three-tab phrase through the current Keys destinations or the open player. The actual worklet applies its instrument programs, pan, effects and master. Keys, pads and transport still work with another tab monitoring the rig. |
| [Original three tabs](https://ai.dweomyr.it/minimidi/virtual-rig/three/) | Use **Play phrase** on Controller or Synth, or **Replay** on Sequencer. Interact with Synth to monitor incoming notes. The two senders can also preview their own notes. |
| [MIDI room](https://ai.dweomyr.it/minimidi/virtual-rig/r11/) · remote surface | Play a pad, **Hold chord**, **R10 phrase** or **R19 score**. Each listener chooses sound independently. Use **Copy surface link** to invite up to three other signed-in people. A fresh plain link starts a separate room. [Hosting and local runner](r11/README.md) |
| [Stack rehearsal](https://ai.dweomyr.it/minimidi/virtual-rig/r21/) | Enabling plays A’s rendered return once. Change the score, queue or fault, then choose **Play return**. [Model](r21/README.md) |
| [Frame rehearsal](https://ai.dweomyr.it/minimidi/virtual-rig/r48/) | Enabling plays the selected track once. Select a different scenario or track and use **Play track**. The preview uses the samples exported by **Save WAV**. [Results](r48/README.md) |
| [Eight-bar replay](https://ai.dweomyr.it/minimidi/virtual-rig/r108/) | Play the score or jump to the chord. Try **Shift + Stop** and compare the queued releases in the two players. [Checks and bare-board source](r108/README.md) |
| [Crossing](https://ai.dweomyr.it/minimidi/virtual-rig/r164/) | Compare **Print** with **Tape** after the rack unloads. Try **Overdub**, **Recall** and **Undo**. Choose step 5 to compare the four-row view with all 32 steps. [Common player and replay](r164/README.md) |
| [Join the band](https://ai.dweomyr.it/minimidi/virtual-rig/r145/) | Try **Play kit + Reed** locally. Start the band, **Join Alpha**, **Hold Dm**, then **Leave** and rejoin. Watch the model release three notes as the backing plays on. [Offline file](https://ai.dweomyr.it/minimidi/virtual-rig/r145/Join.html) · [Rev 6 checks and limitations](r145/README.md) |
| [APC Live](https://ai.dweomyr.it/minimidi/virtual-rig/r116/) | Play **8 bars** locally or follow a simulated Alpha. Hold D4 while editing Bell, race the APC’s Tone knob and reconnect. [Save offline](https://ai.dweomyr.it/minimidi/virtual-rig/r116/STAGE.HTM) · [R116 guide and USB limits](r116/README.md) |
| [Patch views](https://ai.dweomyr.it/minimidi/virtual-rig/r89/) | Follow Main L/R live while changing views. Leave C3 held, add the sixth synth and try removing just Ember R from Main R. [Tests and build](r89/README.md) |

Use `make check-join` for the rev 6 browser session, `make check-replay` for the eight-bar comparison, `make check-stage` for APC Live and `make check-sound` for the other muted Chromium checks. The test starts an isolated server, checks the local runner and standalone files, and rewrites a gallery preview using the shared navigation script. To repeat against port 8106 run `node tests/sound.cjs --live`. Both commands use silent browser output. [Coverage and limitations](tests/sound.md)

## Play a first set

1. Open **Mixer** and choose **Enable sound**. If sound is already on, use **Preview** or **Move audio here**. Keep the Mixer tab open. Start at a comfortable listening level.
2. Open **Sequencer** and press **Play**. After Hours starts with drums on Night Train, bass and pluck on Twin Pluck, and pad and lead on Glass Tide. Open **Patchbay** to follow the notes and meters.
3. On **Rig**, click **Ensemble** in Add a player. Its editor opens in a new tab. The same numbered player appears as a MIDI destination, a mono audio source and a mixer strip. Click **Pad** in the editor to layer it with Glass Tide. Click **Send X** in Patchbay to add echo. Use **Wiring** to drag cables or select a source and destination in turn.
4. Open **APC Key 25**, focus the keybed and hold Q E T. The starter pluck and your new player hear the chord. Try **Strum** as a fifth player. Its two inputs let you hold pitches with the keys and strike them with pads or the kick track.
5. On Mixer choose **Record mix**, then **Stop recording** and **Save WAV**. The take includes the actual effects, faders, pans and master at 48 kHz, stereo, 16-bit. A take stops at two minutes. Finish and save it before moving audio or closing Mixer.

The rig uses one stereo renderer. Choose **Move audio here** in another tab to transfer it. It starts fresh voices and effects on the new clock. Closing the audio tab stops sound. Play again in a remaining tab to continue. Closing a player editor leaves the instrument in the rack. Use × or Remove player to free a strip. Reopening its name or reloading the editor keeps the same instance.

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
