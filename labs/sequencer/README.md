# miniMIDI Sequencer

[Hear Night Train · 34 seconds](fixtures/night-train.mp3) · [Play the browser version](https://nevynit.github.io/miniMIDI-v2/sequencer/night-train.html) · [Open the full workbench](https://nevynit.github.io/miniMIDI-v2/sequencer/) · [C++ interface](docs/interface.md)

[**Open the live desk**](https://ai.dweomyr.it/minimidi/sequencer/) and choose **Demos**. **Enable sound** remembers your choice across demos and labs on this site. Start playback when you are ready. **Mute sound** cuts the browser output immediately. The score, transport and exported files keep their own state.

- **Glasshouse** and **Afterimage** play their straight or recovered events and the separate jump trace. The desk monitor supplies the voices. Use **Glass & Felt** for the two full renders and stems.
- **Memory** plays the edited take from the routed messages, including the opening held notes. **NIGHT 8** and **YD timing** use the NIGHT 8 samples for timed MIDI previews.

**Stock boards** · [Download Pico · RP2040](artifacts/sequencer-pico-rp2040.uf2) · [Download Pico 2 · RP2350](artifacts/sequencer-pico2-rp2350.uf2)

**R141 · Tape relay** · [Loop the band and overdub Felt and Glass](https://ai.dweomyr.it/minimidi/sequencer/tape.html) · [Play and verify](r141/README.md)

**R125 · After you** · [Trade takes and edit Delta’s reply](https://ai.dweomyr.it/minimidi/sequencer/after-you.html) · [Play and verify](r125/README.md) · [Editable timing](r125/fixtures/played-grid.json) · [R122 canon](r125/CANON.md)

**R106 · Two bars clear** · [Play the APC Live rehearsal](https://ai.dweomyr.it/minimidi/sequencer/rehearsal.html) · [Player card and results](r106/README.md) · [Portable score](r106/rehearsal.hpp) · [Timed controls](r106/fixtures/score.csv)

**R92 · Memory** · [Patch and recover eight bars](https://ai.dweomyr.it/minimidi/sequencer/memory.html) · [Firmware interface and proof](r92/README.md) · [Editable take](r92/fixtures/memory-1.json) · [Timed MIDI](r92/fixtures/replay.csv)

**R83 · NIGHT 8 on YD A** · [Inspect the first late block](https://ai.dweomyr.it/minimidi/sequencer/r83.html) · [Results and replay](r83/README.md) · [Board timing](r83/results/timing.csv) · [Timed MIDI](r83/results/midi.csv)

**R47 · NIGHT 8** · [Play the recording starts and Keep 8](https://ai.dweomyr.it/minimidi/sequencer/night8.html) · [Test report and commands](r47/README.md) · [Timed replay](r47/fixtures/replay.json) · [Studio readback](r47/fixtures/settings.jsonl)

**R25 · Afterimage A/B** · [Hear Glass then Felt in 11 seconds](r25/evidence/Glass-Felt.mp3) · [Compare the two versions and export six stems](r25/README.md). Run `make r25-pack` for the private offline player and WAVs.

**R24 · Afterimage** · [Keep the last eight bars as an editable take](r24/README.md) · [Starting project](r24/fixtures/start.json) · [Recorded events](r24/fixtures/take.csv). Run `make r24` for the offline editor.

**R04 · Glasshouse** · [Edit the score and compare two paths to bar 9](r04/README.md) · [Timestamped deliveries](r04/fixtures/trace.csv). Run `make r04` for the offline editor.

**R03 · Jump to nine** · [Hear both landings in 13 seconds](fixtures/r03/two-landings.mp3) · [Play the offline experiment and inspect the trace](fixtures/r03/README.md). Jump over a key-up and keep the low D ringing.

## Night Train

**A bass line, then a band.** Four parts start the loop. The other four join at bar 3. A fill leads into a two-bar breakdown, and the band comes back at bar 11. The Pico plays this 16-bar arrangement of After Hours on its own at 112 BPM.

1. Hold **BOOTSEL** while connecting a stock Pico or Pico 2 with a USB data cable. Release it and copy the matching UF2 to the mounted drive. This replaces the firmware. Expect the board to reboot and the beat LED to pulse.
2. Open **NIGHTTRAIN → START.HTM** in desktop Chrome or Edge. **Listen** asks for audio input permission. Choose the Pico input if prompted. Use headphones or computer speakers for output. You can also monitor **miniMIDI Sequencer** as a stereo 48 kHz USB recording input in a DAW.
3. **Connect Pico** brings up the live score. Shift-click a hat and set **Hits** to 3. Launch **C** for a fill and **B** for the comeback. Select **Pluck → Overdub**, play `A S D F G H J K`, then **End take**. Mute a pass or **Undo take**.

Editing a hit leaves the automatic arrangement running. Launch a scene, record a take or use **Take control** to lead the band yourself. **Stop** lets committed echoes finish. **Panic** cuts the sound. Closing the controller leaves the board playing. Edits live in RAM. **Restart show** and power cycling restore the original score.

**Without a board**, open [Night Train](https://nevynit.github.io/miniMIDI-v2/sequencer/night-train.html) and press **Enable sound** then **Start show**. The self-contained HTML runs the same C++ player and Fixed16 sound engine locally. The MP3 is a native render. Both UF2s passed cross-build, target and embedded drive checks. Physical USB, listening and timing tests remain with the bench integrator.

![Night Train playing in the browser with Pluck selected and a new kick on step 2](fixtures/night-train.png)

[How the Pico plays it](docs/interface.md#night-train-on-the-pico) · [Ensemble integration](ensemble/HANDOFF.md) · [Serial controls](pico/PLAY.TXT)

## Full workbench

[Play After Hours · 9 seconds](fixtures/after-hours.mp3) · [Atlas with an undoable reply](fixtures/atlas-reply.json)

![The eight tracks of After Hours with the bass selected, a step editor and a playable keyboard](fixtures/workbench.png)

### Your first minute in the workbench

| Try this | What you should hear |
|---|---|
| Press **Space**, open **Scenes**, tap **C**, then **B** a bar later. | A drum fill takes over on the next downbeat, the bass keeps its place and the lead drops out. B brings everyone back. |
| Select **Pluck**, play `A S D G H` for two bars, press `C` during the third. | Capture layers those two completed bars onto the playing pattern. Open an empty slot first for a separate two-bar phrase. |
| Press `R`, add an answer on each trip around, press `R` again. Drag an earlier bass hit. | Each pass plays under the next. Mute individual passes below the keyboard. Select Pluck again and **Undo** the entire reply. Your bass edit stays. |
| Choose **Empty session → Free loop**. Play a phrase, then **Close loop**. | The repeat starts immediately. Choose the beat count. **Set tempo** lets the take lead. **Set beats** keeps it independent until **Sync next bar**. |
| Choose **Orbit**. Listen to the pluck, drums and bass. | Three, four and seven beats move against each other. Stop just after a bell to hear two committed echoes. |
| Stop the song. Enable **Arp** and hold a chord. | The arp starts immediately. During playback it joins on the next subdivision. **Track… → Recording port** chooses live keys or generated arp notes. |

**Steps** toggles hits. Hold or Shift-click to select one. Drag it or edit Step to move it with its timing intact. Try Hits, Every, Chance, long gates and Bounce. **Piano roll** stacks chords. **Automation** draws a looping CC shape. **Events** edits literal attacks, releases and messages. A missing release stays missing. Use **Panic** for a deliberate reset.

**Inspector** shows voices, upcoming messages, queue cancellation, seed and output. Inject a clock, mark **This is one**, simulate a 120 ms service gap or cue a simulated audio looper with and without storage. **Save** records the commands, clock advances and routed inputs. **Open** reconstructs the session and leaves playback paused or stopped. **WAV** renders four bars from beat one plus a second of tail.

## Run it

From `labs/sequencer` in the Labs environment, use `make serve`. Open [port 8110](http://localhost:8110/) or `/minimidi/sequencer/` on the protected Labs host. The help button offers the [offline HTML](http://localhost:8110/miniMIDI-sequencer.html). It includes the C++ WebAssembly build, monitor and fonts.

| Command | Result |
|---|---|
| `make native` | C++17 replay tool and tests. Try `printf 'load 1 71\nplay\nadvance 48000\n' \| build/replay`. |
| `make web` | Emscripten, C++20 and Python build the full workbench and the standalone files `dist/miniMIDI-sequencer.html` and `dist/night-train.html`. |
| `make r106` | Compare native and WASM APC Live takes, cross-compile the digital consumer, verify the offline page in muted Chromium and install the demo locally. |
| `make sound-check` | Refresh all installed pages from the existing web builds and check the monitor and navigation in muted Chromium. `make refresh-web` only rebuilds the pages. |
| `make performance` | Render one 16-bar loop to `build/night-train.s16` as stereo 48 kHz signed 16-bit PCM. |
| `make night-train` | Compare native and WebAssembly audio, then exercise the offline controller and browser performance in Chromium. |
| `make score-page` | Run the Ensemble adapter and UI against the local C++ core. See the [handoff](ensemble/HANDOFF.md) for the reduced build. |
| `make check` | Native, WebAssembly, Night Train, Ensemble, desktop and phone browser tests, plus UF2 validation. Set `PY_BROWSER` for a different Python with Playwright and Chromium. |
| `make sanitize` · `make bench` | Address and undefined-behaviour checks, then desktop timing. |
| `make neighbours` | Optional real Lua 5.4 and Prism integration using the sibling labs, CMake and C++20. Produces `build/prism.f32`. |
| `make pico` | Both UF2s and the embedded `build/START.HTM`. Uses Pico SDK 2.1.1 with TinyUSB, Arm GCC, CMake, Ninja, Python and picotool. Set `PICO_SDK_PATH` if needed. |

To embed the headless engine, link `mini::sequencer` from [CMake](CMakeLists.txt). [The public header](include/mini/sequencer.hpp) owns no UI, browser, MIDI driver, patch wiring, Lua VM, synth or sample buffer. P-85 and APC gestures stay with the surface modules. The full workbench can save and reopen sessions. Night Train uses the [USB lab](../usb-descriptors/) in this checkout for its audio, DSP tables and demo drive. Its build products stay inside the sequencer lab.

[Design and measurements](docs/interface.md) · [Agreed playing behaviour](INTERVIEW.md) · [Experiment brief](BRIEF.md) · [Reference performance](fixtures/README.md)

The monitor uses [Space Grotesk](web/fonts/Space-LICENSE.txt) and [IBM Plex Mono](web/fonts/Plex-LICENSE.txt), bundled as WOFF2 under the SIL Open Font License.
