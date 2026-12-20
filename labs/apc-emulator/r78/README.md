# R78 · Night 8 on the virtual APC

[Play Night 8](https://ai.dweomyr.it/minimidi/apc-emulator/set.html) · [R61 replay](../web/set/r61.json) · [Measured results](results.json) · [R68 chooser](../r68/README.md)

**Enable sound**, then **Hear all 32**. This walks each colored square from soft to loud. Press **Play** for the eight-bar band. Play along on the on-screen keys or click **Enable keyboard** and use M and Q on either side of middle C. The first 240 ms of the score are quiet.

## Play, edit and recall

1. **Drums** starts on Pocket. Four squares across and two down play Kick, Snare, Hat, Open, Clap, Low, High and Ride. Each 2×2 square has 96 and 127 above 32 and 64. R46 ships one original kit and tests its loudest hit at 120. Here the loudest corner keeps R68's 127. The top pads use Pocket at 100, 67, 75, 89, 106, 119, 133 and 150 percent speed. Changes affect subsequent live and track 4 hits. A sounding hit and the original band keep their tuning.
2. **Voice** starts with Reed below MIDI 60 and Halo from 60 up. Hold Sustain and play B3 and C4. Change pages and voices before lifting the pedal. New strikes follow the new split. The old releases follow their original voice. K1 or a numbered pad moves the split from 48 to 72. Choose Reed, Halo or Soft Keys independently on each side. Halo uses Soft Keys beyond its 60–96 region. The last two top pads switch the shared Ember insert.
3. **Patterns** has On Play and First note at top left. Record arms T4. Play preserves an opening rest. In First note a key or a translated drum strike starts the take once. While running, Record opens or closes the pass. Pause closes an active pass, Stop rewinds and disarms. The band runs once, T4 loops every eight bars when populated. Tap bottom pad 2 for a Halo break at the next bar, pad 1 to relaunch the Halo part from its beginning, pad 3 to cancel. A white pad means queued. Stop restores the original arrangement. Clear T4 at top right erases its RAM part while stopped.
4. **Mixer** maps rows to lower keys, upper keys, drums, band and Main. Tap the sixth bottom pad for 75% Main. K2–5 scale new attacks via velocity, K6 changes the kit tuning, K7 switches Ember and K8 sets Main after the insert. At zero Main the preview is silent.
5. **Files** after Stop. Select Save as. Use the R66 keypad, K1 for the cursor and OK for preview, or **Type JAZZ 90**. Check the OLED. A fresh press and release of Track 1 saves a new name. Track 2 replaces an existing one. ESC cancels. Change Main, select the saved name with K1 or the numbered pads, then Load and Track 4. Check Main, split, voices, tuning, record mode and T4. Recall waits for keys and sustain to be released. It always opens stopped and unarmed. Use at boot needs Track 3 separately. Restart discards RAM edits and opens the boot choice or the default NIGHT 8.

The five tabs emit the R68 gesture. Shift + Select on cable 1 opens the picker. Release a blue pad to switch or a green pad to stay. Shift + Left goes back. Sustain is immediate CC64 on cable 0. Shift + Stop is Panic. Shift + Play resumes input. Shift + Record switches the start condition while unarmed. This arrangement uses five original chooser positions. Other cells remain dark. The [full ten-page map](../web/map.html) still has the R31 routing layouts and mode buttons. The independent [R09 controller](../web/apc-key-25.js) is unchanged.

## Physical comparison for a separately assigned R61

Use **Print control card** on the page. A disposable copy of the pack and a separate hardware assignment are needed for physical comparison. This round used memory and browser sinks only.

| Action | Expected observation |
| --- | --- |
| Start NIGHT 8, Main 100, Play | Internal 125 BPM. Reed chord at frame 11,520. First nonzero sample 11,530. The original 350 events finish inside [0, 737280). |
| Sweep the unmodified Pocket pads | The first square uses notes 16, 17, 24, 25 in order. The last uses 6, 7, 14, 15. Each square has one hue and four increasing levels. The soft kick peaks at 3,135 and the loud kick at 12,443 in PCM16. |
| Hold B3 and C4, pedal down, release keys. Shift 98 + Select 86, hold pad 24 | White Voice preview. OLED shows CHOOSE A PAGE and VOICE. Release 24. SUSTAIN remains on. Change lower to Soft with pad 34, K1 +5, play C4 again. Expect one voice from each melodic instrument. Open Files with 39, release C4 and the pedal. All tails end. |
| Play freshly, choose Patterns 35, tap note 1 during bar 4 | The next-bar launch is white, then green at bar 5. At 48 kHz one bar is 92,160 frames. The offline request at 300,032 applies exactly once at 368,640. Queue Halo, cancel before the next bar, then stop. |
| Rehearse JAZZ 90 on a fresh copy | Choose Low tuning, split 65, Soft / Halo, Dry, Main 72, First note. Record A4 for 7,680 frames. End take, Stop. Files 39, Save as 32, then 28 32 5 5 6 23 37 15 14 7. The 1 and DEL test correction. Release OK before confirming with Track 1. |
| Restart, recall, then set boot separately | First restart opens NIGHT 8. Select the second folder, Load 33 then Track 4. Check JAZZ 90 v1, the settings above and two T4 rows. Use at boot 39 then Track 3. Restart now opens JAZZ 90. Naming it again requires Track 2 for replacement. |

The printable card uses a simpler 75% manual mix check. The replay uses 72% to exercise finer K8 increments. The replay has nine ordered cases, 270 MIDI packets and 57 panel checks. Each input is `[frame, cable, status, a, b]`. Service the preceding half-open interval at 48 kHz in 64-frame blocks. Apply equal-frame edges in list order. A checkpoint includes OLED lines, SHA-256 of the 1,024 SSD1306 bytes and all lit MIDI triples on cable 1. Clear unlisted lights. Respect each case's fresh seed or same-card restart. These frame times define a software comparison. For a camera check hold each preview long enough to compare a baseline, visible change and clearing to timestamped MIDI and OLED logs. Measure physical skew and display service independently.

## One firmware path

[prepare.sh](prepare.sh) exports pinned source trees into ignored build space. R76's own builder regenerates and verifies the 18-file R46 project. [assets.py](assets.py) supplies empty buffers in place of compiled source bytes. [band.hpp](band.hpp) reads the selected revision's actual SQC1, MMI1 and 12 source files from FatFs. It validates and primes them before playing. There is no alternate synth mock or prerecorded soundtrack.

| Source | Shared code used here |
| --- | --- |
| labs/mmedia a26b3941703a | R46 NIGHT 8, original SoundFont Reed, Decent Sampler Halo and Pocket, relative manifest, score, license and reference |
| labs/dsp-vm cc62abd4e357 | R76 Deck, R64 Soft Keys, sample player, Fixed16 Studio tables, Ember. Same 6 sampled and 8 starter voice limits. 6,140 bytes primed into a 32 KiB cache |
| labs/sequencer 3027d79abf03 | R47 NIGHT 8 loader, Performance owner, recording, internal clock, queued scene and shared sequencer |
| labs/object-store 45009875cc35 | R65 directory, Save as, replace, load, separate boot, verified two-revision publication, FAT16 RAM disk and seed |
| labs/apc-emulator abdf37596095 and baf530e65e5c | R66 editor and OLED, R68 chooser and hit mapping. [panel.hpp](panel.hpp) owns edge ordering, feedback and confirmations |

The original port IDs stay at the APC boundary. Inside R47, keys use source 1 and generated, 400 ms drum notes use Aux 2. Only musical input reaches the recorder. Chooser gestures cannot trigger First note. Live, T4 playback and band use distinct R76 source IDs. The same key can ring across a preset change. Changing a kit scales only a new Pocket voice's sample step. The tuning model does not recalculate R76 stream admission cost. Measure the fastest variation with real storage before setting a deadline.

[settings.patch](settings.patch) extends only the exported R65 copy. Keep the 18 relative files and R65 manifest codec. The committed 512-byte sector also carries an AP1 tag at 37, then a 462-byte settings image at 40 covered by R65's existing CRC. Unextended seeds use the defaults. The image includes up to 56 T4 rows of little-endian 32-bit tick, status, a, b and source. Saving the final setup applies it throughout T4. Live parameter movements are not automation. Keep the marker and folder together. A loose R46 export or an unmodified R65 reader cannot restore the extension. A larger project codec for takes is an R61 integration question. A rejected 58-event take stays in RAM with no write.

Only a successful explicit commit snapshots the virtual 8 MiB disk in IndexedDB. No autosave of edits, uploads, real card or media API. When browser storage is unavailable or another tab saves first, a visible warning indicates tab-local storage. Different browser origins have their own cards. Clearing the origin's data loses this simulated storage. The standalone file embeds only original fixtures, engine and replay.

## Build and evidence

From the lab directory in the linked Labs clone, with the pinned Git objects, Emscripten, Pico SDK FatFs, CMake/Ninja, GNU C++20, Arm GNU, Python 3, Node 22 and Playwright Chromium available, run

```sh
make sampled
make serve                  # only if the existing 8103 origin is absent
# In another shell for the live-origin check
export APC_LIVE_URL="http://$(hostname -I | awk '{print $1}'):8103/"
make -j3 check-all sampled-arm map-arm files-arm RIG_WEB=/workspace/labs/virtual-rig/labs/virtual-rig/web
node r78/replay.cjs web/set/r61.json
```

[check.cjs](check.cjs) compared 3,506,624 stereo frames, 584 input packets and 70 state, OLED and feedback checkpoints between sanitized native C++ and WASM. The original 737,280 frames matched R46 on each channel. [Results](results.json) include all 32 isolated peaks and the saved-take hash. Save, explicit reload and marked boot produced the same 49,152-frame stereo sample passage after settling. Soft Keys retains oscillator phase between attacks, so equivalent starting oscillator state matters for exact comparisons.

The full score peaked at 20,643 with five voices. The pressure case added four sustained keys and a kick over the first chord. Two sampled voices were stolen at the six-voice limit. Every release cleared. No starved blocks, missing reads, dropped layers or clips at the tested checkpoints. A same-size edit to the copied Kick WAV prevented Load and preserved RAM edits. [Browser checks](browser.cjs) cover the standalone file with networking off, the hosted prefix and port 8103, muted Web Audio buffers, keyboard, touch, save cancellation, reload, restart, the return link, downloads and seven widths. [replay.cjs](replay.cjs) checks the exported file independently and produces the original stereo WAV.

| Relocatable GNU Arm build, -Os | Text, read-only data and time-critical sections | Data + BSS | Modeled sample bank |
| --- | ---: | ---: | ---: |
| M33 softfp | 69,046 B | 208,414 B | 183,414 B in planned PSRAM |
| M33 internal | 69,046 B | 391,828 B | Included in BSS |
| M0+ soft | 73,119 B | 208,414 B | 183,414 B external required |

These object sizes exclude the board's block driver, startup, stack, final linker placement, USB, display drivers and the rest of firmware. Reserve time-critical code and tables separately if copied into SRAM. A stock RP2040 cannot hold this full bank internally. The host-only 8 MiB simulated disk is separate from target RAM. R65 operations and setup reads are synchronous. Hardware needs measured storage and display scheduling, particularly during any live monitoring. The browser queues roughly 42 ms of audio ahead. These tests establish software correctness, with no board deadline, physical sound, camera or power-loss claim.

Generated outputs live under `build/` as `APC-Night-8.html`, `APC-Night-8-card.pdf` and `Night-8.wav`. Keep the [GridPico and mMedia MIT notice](../GRIDPICO-LICENSE) and [FatFs notice](FatFs-LICENSE) with redistribution. The hosted JS and standalone HTML retain both.
