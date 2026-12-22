# mMedia

[**Open mMedia in the miniMIDI gallery**](https://nevynit.github.io/miniMIDI-v2/mmedia/) · [Instrument sources](docs/CATALOG.md) · [SD card layout](docs/SD-CARD.md) · [Lab brief](BRIEF.md)

Choose **Enable sound** once, then press Play or a key. Demos and labs on the same origin remember the setting and share changes across tabs. **Mute sound** immediately cuts output, clears held notes and cancels pending phrases. Restoring sound never starts playback. If browser storage is blocked, the switch still works in the current page.

**[Studio146 for PiZero](https://ai.dweomyr.it/minimidi/mmedia/#r146)** · [Travel and Linux hookup](r146/PLAY.md) · [Measurements and build](r146/README.md)

**[PiZero SD polyphony](https://ai.dweomyr.it/minimidi/mmedia/#r139)** · [First notes and on-board Prepare](r139/README.md) · [Measured scores](r139/measured.md)

**[Prepare higher octaves](https://ai.dweomyr.it/minimidi/mmedia/#r142)** · [R142 findings and reproduction](r142/README.md) · [C++ Prepare and board comparison](r142/BOARDS.md)

Choose Dusk or Tide, review the space needed, then press **Prepare**. Compare the same notes with the compact R134 reader. Download a separate playable preset folder. You can also select a local SoundFont or loose Decent Sampler preset. Processing stays in your browser.

**[Try the USB sample player](https://ai.dweomyr.it/minimidi/mmedia/#r134)** · [R134 reader and Alpha handoff](r134/README.md) · [Digital measurements](r134/results.txt)

Compare four original instruments in SoundFont and Decent Sampler format. Play Dusk at C4, increase the read time from 34 to 68 ms, then drop to C3. The trace shows each refill and gap. The compact Alpha reader runs locally in WebAssembly with generated files.

**[Try Night Keys](https://ai.dweomyr.it/minimidi/mmedia/#r115)** · [Download the offline card studio](https://ai.dweomyr.it/minimidi/mmedia/R115.zip) · [R115 handoff and measurements](r115/README.md)

Open `miniMIDI/R115-01/START.HTM` after extracting the ZIP. Play a sampled D minor chord, change Attack and Release, then try the same phrase on the simulated Alpha. The card includes the full mMedia editor, APC Live simulator and eight-bar Alpha rehearsal. Its optional Alpha USB destination needs a deliberate MIDI output choice. The offline checks used a simulated port.

**[Play the NIGHT 8 concert bank](https://ai.dweomyr.it/minimidi/mmedia/#r98)** · [R98 format and build](r98/README.md) · [SD folder](r98/stage/) · [Embedded bank](r98/flash/BANK.BIN) · [Decoder vectors](r98/vectors.json)

Try the four pad velocities, then play two bars at 120 BPM. Switch from **SD bank** to **Flash** and play again to compare the shorter attacks and the rests where Halo used to answer. **Download both banks** includes both MMB1 images, their checksums and the MIT license. **Check a BANK.BIN** compares a file locally without changing the preview.

**[Open the Reed editor on the Labs host](https://ai.dweomyr.it/minimidi/mmedia/#r90)** · [R90 portable instrument](r90/README.md) · [Manifest](r90/manifest.json) · [Saved state](r90/results/state.json)

Adjust Reed in the card editor or on the simulated APC. Use **Play** beside the waveform to hear those exact two bars through the R46 sampler and Ember. Save, move the folder and remove the page to try the flash editor. **Save playable HTML** takes the current editor and values offline, with its own sound switch. Both firmware ZIPs retain the original sound, Ember, Lua, presets, APC layout and state.

**[Play NIGHT 8 on the Labs host](https://ai.dweomyr.it/minimidi/mmedia/#r46)** · [R46 portable performance](r46/README.md) · [Manifest](r46/manifest.json)

Enable sound and choose **Play** for eight bars of Reed keys, Halo bells and Pocket drums. **Download ZIP** includes the generated sounds, native score, event list, Lua setup and index. Unzip, move the whole folder and use **Check folder** to verify it locally.

With sound enabled, press **Play demo** to hear Glass Bells. Try the **Soft** preset, tap the piano or press A S D F G. Choose Cloud Keys or Copper Pluck in the dock. Close the player, choose **Compare SoundFonts** and press **Play**. Switch A and B while the song runs. The browser generates all three instruments on demand. No card or downloads are needed for the demo.

## Play your own instruments

1. The illustrated catalog links to sources for 75 SoundFonts and 12 Decent Sampler bundles. Choose a cover for the source page. Download packs from their creators, extract them and keep the sample folders beside their presets. Third-party instruments are not bundled.
2. Select **Open folder** and choose `miniMIDI` or `Samples` on a mounted drive. Selecting `miniMIDI` includes sibling MIDI folders. The app reads only the folder you choose. Some browsers call the fallback chooser an upload. The files stay on your device. Use desktop Chrome or Edge for the directory picker and optional MIDI.
3. Filter by folder or search for a title, creator, file or patch. Open a local cover to play. The dock follows the visible results and its badges show preset counts. **Back to catalog** clears the session. Reselect the folder after a refresh.
4. Play A W S E D F T G Y H U J K, tap the keyboard or choose **Connect MIDI**. Space stops the phrase. Left and right step across preset and instrument boundaries. Page Up and Page Down change pages. 1–9 and 0 choose one of ten results. Enter selects the first visible result in a patch search. Selecting a patch or raw sample leaves it quiet until you play a key, **Try a phrase** or **Play sample**.
5. [Compare SoundFonts](https://nevynit.github.io/miniMIDI-v2/mmedia/#compare) with a built-in study or a local MIDI file. The comparison opens with two generated banks when no collection is loaded. Switching A/B keeps the current song position. Start with small GM banks. Single-instrument banks may lack requested programs and two large banks can exhaust tab memory. The SpessaSynth link opens a separate site with its own file selection.

The Decent Sampler preview handles mapped WAV and uncompressed AIFF samples, with AIFF previews limited to ten seconds. It omits effects, loops and scripted layers. The sampler below has a separate playback engine. The R46 player uses one verified sequencer performance. General project editing and writing to cards remain [future work](BRIEF.md).

## Make a playable miniMIDI set

**Enable sound → Play demo → close the player → Prepare for miniMIDI → Prepare.** Try a phrase, then play the keys yourself. Change **Velocity**, switch on **Ember FX** or connect the first available MIDI input. The lime mark follows the most recently selected layer. Under **Voice limits**, try six layers and an 800 kB/s source budget. The browser runs the sampler's voice allocation and the actual DSP-VM effect. Its file reads and audio scheduling have different timing from a board.

1. Choose a preset on an instrument card. Preparation checks the whole source locally and builds a directory of playable byte ranges. To trim a very large preset, choose an optional **Key range** before preparation. All keys are available by default.
2. **Save index** downloads one small `.mmi` file. Or **Add to set**, close this instrument, add a second and **Save set**. Program Change 0, 1, … selects them in that order. The size indicator checks A's 16 KiB, 64-file index limits. A also needs a compatible card layout and enough streaming capacity.
3. Reopen the same folder and use **Open index** on an instrument card. Keep the relative layout intact. A move of the folder is fine. A changed file needs a fresh index. The index contains paths and checksums, so treat it as private. Store it separately from the originals.

Use uncompressed PCM16 SoundFonts or loose Decent Sampler XML with PCM16/24 WAVs. The sampler resolves velocity layers, alternate takes, loops and release samples. Check warnings for skipped regions, unsupported modulation, scripts, missing assets and effects. SF3, compressed libraries, AIFF playback and custom interfaces are outside this renderer. A saved index contains no PCM. The browser downloads it locally. Loading it into a physical board still uses the DSP-VM R12 RAM fixture.

The source is in `src/indexer.js` and `src/sampler.js`. To regenerate the bundled WASM, run `bash sampler/build.sh /absolute/path/to/labs/mmedia` from the DSP-VM lab with R12 checked out. Only the compiled sampler goes into `src/sampler-wasm.js`. See that branch's `labs/dsp-vm/sampler/README.md` for the format, tests and board procedure.

## Run and verify

From `labs/mmedia` with Node 22.12+ or 24, npm and Python 3, run

```sh
npm ci
npm run build
npm run serve
```

Open `http://localhost:8107/`. The server binds to `0.0.0.0:8107` and serves only `dist/`. The protected host strips the `/minimidi/mmedia/` prefix. For local editing use `npm run dev`. Serve the modules over HTTPS or loopback HTTP. Nothing needs to be installed on a card.

```sh
# Use a private browser cache in the shared Labs container.
export PLAYWRIGHT_BROWSERS_PATH=0
npx playwright install chromium --only-shell
npm test
```

After changing the app, run `npm run build`, `npm run snapshot` and `npm test`. Commit the refreshed `artifacts/` alongside the sources. The [gallery build](../../docs/showcase/README.md) runs without a network connection. It takes the checked Vite assets from `artifacts/` and the three illustrations and credits from `public/`. Tests compare this snapshot with `dist/` and exercise the real player using generated inputs. Hardware, a full collection and real USB snapshots need separate checks.

## Credits and source notes

See [architecture](docs/ARCHITECTURE.md), the [release checklist](docs/ROADMAP.md) and [maintenance guidance](AGENTS.md). The player uses [SpessaSynth by Spessasus and contributors](https://github.com/spessasus/SpessaSynth). Include [dependency notices](public/credits.txt) with the build. The MIT license covers the project code. Downloaded packs retain their own terms. The SoundFont illustration sheets were generated for this guide with OpenAI. Decent Sampler artwork is read from the user's folder when available.

The catalog includes mirrors and 28 SoundFonts with unconfirmed authors. Check the original publisher’s credits and usage terms. Filename matches cannot establish authorship, version or license. Links and availability can change.
