# miniMIDI Studio

[Flash Pico](artifacts/miniMIDI-studio-pico.uf2) · [Flash Pico 2](artifacts/miniMIDI-studio-pico2.uf2) · [Listen to the board and watch its CPU](https://nevynit.github.io/miniMIDI-v2/studio/Studio.html) · [Open the Afterglow project](studio/AFTER.MMS)

**[This R08 build](artifacts/miniMIDI-Studio.html)** · [Six-cover test results and limits](r08/README.md)

Choose a cover → **Lua** prepares the set and exits → **Sequencer** plays the notes and cues → **Patchbay** drives the Fixed16 rack.

## Play without a board

Save [the local Studio HTML](artifacts/miniMIDI-Studio.html) and open it in desktop Chrome or Edge. Click **▶ Simulate Pico** to play Afterglow. The same choice is on **START.HTM** inside these UF2s. Simulation needs no serial port, microphone permission or network connection. The public gallery may run an older build.

| Try this | What happens |
| --- | --- |
| **Glass Tide** → DSP-VM | Play six voices. Compile a draft, install it in the simulation and play it on the keys. |
| **Night Train** → Sequencer | Edit the steps while the sequencer plays. |
| **Night Ferry** → Patchbay | Hold a scene and change where each part goes. |
| **Tide** → Lua | Run a score or enter `eval print(mm.studio.get("master"))` in the console. |
| **Loop audio** → USB L and R | Play a local file through the mixer. Send X to echo and Y to reverb. **Stop loop** removes the input. |
| **Connect MIDI** | Choose a keyboard for Keys A or B. Under External controller, optionally select an output for each USB destination you patch. |

**Save project** downloads a portable `.mms` file. To play it on the board, choose **End simulation → Connect Pico → Load project → Listen**. The project includes the music and editor drafts. Audio files stay local. **Save in browser** stores the boot performance for this page in browser storage when available. Starting the simulation recalls that performance. Closing the tab ends the simulation.

The **WASM render** meter compares time spent rendering with the duration of the audio produced. The **USB** and **DSP** core meters appear when a real Pico is connected. Use hardware for USB timing, CPU headroom and peripheral tests.

## Play on the Pico

Hold **BOOTSEL** while plugging in a Pico with a USB data cable. Release, copy the right UF2 to the boot drive and wait for **STUDIO**. Open **START.HTM** in desktop Chrome or Edge. Close other serial clients. Choose **Connect Pico → miniMIDI Studio → Listen**. Allow microphone access for USB capture. Set **From Pico** to the miniMIDI line input and **Play through** to your PC speakers or headphones. Click **Test speakers** for a low note on the left and a higher one on the right, then press the pink **Afterglow** cover.

**One side missing?** Follow the signal from the Pico to your speakers.

| Check | What to try |
| --- | --- |
| Master shows **L only** or **R only** | In Perform, click **Stereo mix** to connect both synths and the kit to both sides. This keeps pan, levels, mutes, effects and USB routing. The **L** and **R** buttons change individual connections. Pan can only balance connected sides. |
| Master shows both sides but the input meters disagree | Check the selected line input. If Studio reports **Mono input**, choose a stereo recording device in Windows and click **Rescan**. |
| Both input meters move but one speaker stays quiet | Try **Test speakers**. The chime goes straight to the selected PC output. Check **Play through** and the PC balance. |

On **Night Ferry**, moving a mixer control holds the current scene. In bars 5 and 6, the right channel comes from **Synth A → X** and **Synth B → Y**. Turn those sends back on to restore the scene’s right side. The individual strip meters are before routing and pan. The two Master meters show the actual output.

If the input meters move but you hear nothing, check **Monitor volume** and try another output. **System default** follows normal browser playback. Use it only when the PC default is separate from the Pico. If the chime is silent too, check the browser tab and the Windows volume mixer. Changing the connected devices stops monitoring. Press **Listen** again after reconnecting.

**Empty menus** · Click **Rescan** after granting microphone access. If the browser hides device names, set the Windows input to miniMIDI and the output to your speakers. Choose **System input** and **System default** in Studio. This opens whichever input the computer uses, so check the Windows selection first.

You can try the chime without a board. Open the updated HTML from your computer, press **Listen**, leave **From Pico** unselected and choose your speakers. The same file can control the previously flashed Studio. The read-only board drive gets the new page when you flash the updated UF2.

Three-beat bells cross a seven-beat bass line. Lua sends single notes through a chord program, changes scenes and sweeps a filter into an echo. Try muting **FX Y** to hear how much space the repeats add. Then play **Keys B** and watch the three voices on Synth B.

## One cable, one band

```text
External keys → computer → USB MIDI A/B ─┐              ┌→ USB MIDI A/B
Onscreen keyboard → serial ──────────────┤              ├→ Record
8 sequencer tracks ──────────────────────┴→ Patchbay ───┴→ synths + kit
                                               ↕                 │
                                          MIDI program           ↓
Computer stereo playback → USB L/R → Patchbay audio ───────→ mixer → USB capture
                                           └→ FX X → FX Y ───┘
         Lua prepares the set once → sequencer cues change scenes, patches and mix
```

The board runs the score, routing, instruments, effects and scripts. The page carries its own assembler and sends compiled programs over Web Serial. It also forwards performance controls and plays the board's USB capture. Close the page and the powered Pico keeps playing the score and its cues. Browser monitoring, the interactive terminal and forwarded MIDI end. A DAW can take over monitoring at 48 kHz. Keep the return out of the Pico's playback stream to avoid feedback.

**STUDIO** is a read-only USB drive. The DSP-VM, Sequencer, Patchbay and Lua shortcuts open views of the same offline app. Use its tabs to keep the serial connection. **Studio.html** in the repository is a separate listening room with recordings, synchronized measurements and five screenshots from the live editor test. Download and open it locally without a Pico.

## Try each cover

Launching a cover or choosing **Run setup** replaces live edits. Save a project before switching. Each cover opens its matching source in **Lua**. Try adding `p.tempo(120)` above `p.start()`.

**Take over** pauses future cues while notes continue. **Follow cues** rejoins at the next event. **Halt** stops the transport. **Start** plays from the beginning. On the board, closing the controller leaves a running score on the powered Pico. **End simulation** shuts down the virtual Pico.

| Set | Try this |
| --- | --- |
| First Light | Watch one sweep change colour, echo feedback and pan. Take over and pan the synth against the kit. |
| Glass Tide | Listen to the six-voice rack, then take over with your keyboard. Try Harmony and change the third of a held chord. |
| Night Train | Follow the 16-bar arrangement. Tap steps on the grid, shift-click a hit to change its gate or chance, then overdub and undo a take. |
| Night Ferry | Watch call and reply move through four routings. Take over in Patchbay to hold a scene and reconnect a track. |
| Tide | Change the first root from 50 to 54 in Lua. Run setup and inspect track 5 in Sequencer. It starts on 66. |
| Afterglow | Open the installed filter in DSP-VM, follow its send into the delay and edit the chord line on track 8. The editable project is also on the drive as **AFTER.MMS**. |

## Build your own

1. **Play from a computer.** In Perform choose **Connect MIDI**, select the keyboard and choose **Keys A** or **Keys B**. Under **External controller** select matching miniMIDI outputs or leave the serial fallback. Keep the page open. A DAW can also address either USB MIDI port directly. This firmware operates as a USB device.
2. **Make a sound.** In DSP-VM choose Synth A or B, **Load draft**, edit the assembly, **Compile → Install on Pico**. Compare the installed checksum with the editor. The dual rack has 2 + 3 voices and a kit. The alternate bank gives one instrument six voices. Changing banks replaces both synth programs. Installing pauses the music. Press Start to resume.
3. **Connect it.** In Patchbay connect a keyboard or track to a synth, the kit or USB MIDI. To harmonize, feed the MIDI processor and connect its return to an instrument. To record the original notes, also connect the keyboard to Record, then arm a track in Sequencer. To record the harmony instead, move Record to the processor return.
4. **Process real audio.** Play to miniMIDI Studio from the computer. Enable X on USB L and R, select echo and enable Y on the X return. Set Y to reverb. For wet only, remove the direct L/R paths in Patchbay. Leave the input strips unmuted so the sends still run. Try the editable Octave effect on X. The stereo dry path and two mono returns share seven faders, pan, mutes and a stereo master.
5. **Conduct it.** In Lua try `print(mm.studio.get("master"))` and `assert(mm.studio.send("master", 80))`. The console talks to the live system. On Afterglow try `eval mm.project.wire("keys2", "direct")` between notes to switch from triads to one note. Use `"chord"` to switch back.

**APC Key 25 mk2** · Select port one for keys and port two for the panel. The first six top pads launch the six covers in order.

| 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| A preset | A tone | A level | X effect | B preset | B tone | B level | X amount |

## Keep the music

- **Save project** downloads a `.mms` with the board state, score, installed programs, mix, routes, script and available editor drafts. Keep this copy for source edits. **Load project** can execute Lua. Only load trusted files.
- **Save to Pico** stores one boot performance including executable patches. Press **Mute monitor** and stop other USB audio clients first. Use **Recall boot** to reload, or **Clear boot** to start silently again. Flash holds the performance. Drafts and source for editing stay in the computer file.
- Saving stops playback and closes the take. If the set was playing it restarts from the top on recall. Held notes, live terminal state and echo tails are transient. Flash writes happen only on explicit save or clear.

## What fits

Both builds fit the 2 MiB flash layout with the 64 KiB boot reservation. The [R08 checks](r08/README.md) covered two laps per set, manual control, file round trips and matching native and WASM stereo checksums. The current images have only been tested offline.

### Earlier hardware measurements

The stock 125 MHz RP2040 ran stereo 48 kHz USB audio in both directions with 64-frame blocks, Fixed16 DSP and 4 Hz telemetry. Playback from the computer was silent during the music captures. The 137-second listening room includes 125 seconds of measured playback plus lead-in and tails.

| Set | USB and controls | Audio | Slowest block of 1,333 µs |
| --- | ---: | ---: | ---: |
| Afterglow | 21.67% | 73.22% | 1,289 µs |
| First Light | 15.61% | 65.77% | 1,262 µs |
| Glass Tide | 11.69% | 47.73% | 902 µs |
| Night Train | 17.35% | 53.03% | 1,059 µs |
| Night Ferry | 11.67% | 43.10% | 1,005 µs |
| Tide | 22.14% | 52.25% | 1,203 µs |

[Recorded counters](artifacts/studio-results.json) cover these steady runs. No missed DSP deadlines, buffer errors, MIDI drops, faults or clipped output samples. Night Ferry had one 1,999 µs gap between USB capture callbacks, above the 1,800 µs warning level. A separate 36-second repeat had no late callbacks or audio errors. The smallest measured margin was **44 µs**.

Watch the worst block and errors as well as mean CPU when adding a patch. The separate browser stress test registered a missed deadline while switching sets. Loading programs, switching sets and saving can interrupt playback.

Studio brings six performances together with bounded Pico versions of the editors. Four program slots accept compatible Fixed16 instruments, a MIDI program and a mono X effect. Y uses built-in effects. The desktop labs have larger capacities and additional program types. See the [integration notes](studio/CONTRACT.md) for limits and rebuild steps.

**Original bench coverage** · RP2040 flash 947,668 bytes. The USB drive matched all 3,840 sectors. Both MIDI cables, project recall, six voices, effect returns and autonomous boot after a watchdog reset passed on hardware. Browser tests used the offline pages, a physical serial bridge and real USB audio with substitute permission dialogs and a simulated external controller. The physical APC, browser pickers and a cold power cycle remain manual checks. The original Pico 2 image was build-checked only.

**R08 firmware** · Pico uses 1,455,140 bytes of flash and Pico 2 uses 1,441,864. Their read-only drives match. Current board CPU, latency and power-cycle behavior remain unmeasured.
