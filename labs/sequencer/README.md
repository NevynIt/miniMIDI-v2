# miniMIDI Sequencer

[Play After Hours · 9 seconds](fixtures/after-hours.mp3) · [Open the local workbench](http://localhost:8110/) · [Atlas with an undoable reply](fixtures/atlas-reply.json) · [C++ interface](docs/interface.md)

**Stock boards** · [Download Pico · RP2040](artifacts/sequencer-pico-rp2040.uf2) · [Download Pico 2 · RP2350](artifacts/sequencer-pico2-rp2350.uf2)

Hold **BOOTSEL** while plugging in the board with a USB data cable. Release it and copy the matching UF2 to the mounted drive. This replaces the existing firmware. The board reboots into **After Hours**. Expect the onboard LED to pulse with the beat and USB MIDI to carry all eight parts. Use a serial terminal on the new USB CDC port. Press `?` for help, `1` then `m` to drop the kick, `m` to bring it back, `b` for a variation and `.` for timing and USB statistics. No other hardware is needed for the controls. Both images passed build and target checks. Physical USB and timing tests are pending.

To hear the board, open the workbench, stop browser playback, press **MIDI**, select **Sequencer** as input and enable channels as tracks. Leave the output off to avoid a return path. Web MIDI needs a supporting browser, permission and localhost or HTTPS. The board sends MIDI. The separate browser monitor or an external instrument supplies the sound.

![The eight tracks of After Hours with the bass selected, a step editor and a playable keyboard](fixtures/workbench.png)

## Your first minute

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
| `make web` | Emscripten and Python build `dist/` and `dist/miniMIDI-sequencer.html`. |
| `make check` | Native checks, Node/WASM comparison, Playwright Chromium on desktop and phone, UF2 validation. Set `PY_BROWSER` for a different Python with Playwright and Chromium. |
| `make sanitize` · `make bench` | Address and undefined-behaviour checks, then desktop timing. |
| `make neighbours` | Optional real Lua 5.4 and Prism integration using the sibling labs, CMake and C++20. Produces `build/prism.f32`. |
| `make pico` | Both release images using Pico SDK 2.1.1 with TinyUSB, Arm GCC, CMake, Ninja, Python and picotool. Set `PICO_SDK_PATH` if needed. |

To embed the headless engine, link `mini::sequencer` from [CMake](CMakeLists.txt). [The public header](include/mini/sequencer.hpp) owns no UI, browser, MIDI driver, patch wiring, Lua VM, synth or sample buffer. P-85 and APC gestures stay with the surface modules. The USB demo and browser sessions use RAM. Save to a file in the browser to keep your work.

[Design and measurements](docs/interface.md) · [Agreed playing behaviour](INTERVIEW.md) · [Experiment brief](BRIEF.md) · [Reference performance](fixtures/README.md)

The monitor uses [Space Grotesk](web/fonts/Space-LICENSE.txt) and [IBM Plex Mono](web/fonts/Plex-LICENSE.txt), bundled as WOFF2 under the SIL Open Font License.
