# mMedia

[**Open mMedia in the miniMIDI gallery**](https://nevynit.github.io/miniMIDI-v2/mmedia/) · [Instrument sources](docs/CATALOG.md) · [SD card layout](docs/SD-CARD.md) · [Lab brief](BRIEF.md)

Press **Play demo** to hear Glass Bells. Try the **Soft** preset, tap the piano or press A S D F G. Choose Cloud Keys or Copper Pluck in the dock. Close the player, choose **Compare SoundFonts** and press **Play**. Switch A and B while the song runs. The browser generates all three instruments on demand. No card or downloads are needed for the demo.

## Play your own instruments

1. The illustrated catalog links to sources for 75 SoundFonts and 12 Decent Sampler bundles. Choose a cover for the source page. Download packs from their creators, extract them and keep the sample folders beside their presets. Third-party instruments are not bundled.
2. Select **Open folder** and choose `miniMIDI` or `Samples` on a mounted drive. Selecting `miniMIDI` includes sibling MIDI folders. The app reads only the folder you choose. Some browsers call the fallback chooser an upload. The files stay on your device. Use desktop Chrome or Edge for the directory picker and optional MIDI.
3. Filter by folder or search for a title, creator, file or patch. Open a local cover to play. The dock follows the visible results and its badges show preset counts. **Back to catalog** clears the session. Reselect the folder after a refresh.
4. Play A W S E D F T G Y H U J K, tap the keyboard or choose **Connect MIDI**. Space stops the phrase. Left and right step across preset and instrument boundaries. Page Up and Page Down change pages. 1–9 and 0 choose one of ten results. Enter selects the first visible result in a patch search. Only the autoplay preference persists.
5. [Compare SoundFonts](https://nevynit.github.io/miniMIDI-v2/mmedia/#compare) with a built-in study or a local MIDI file. Changing a bank resumes at the same position. Start with small GM banks. Single-instrument banks may lack requested programs and two large banks can exhaust tab memory. The SpessaSynth link opens a separate site with its own file selection.

The Decent Sampler preview handles mapped WAV and uncompressed AIFF samples, with AIFF previews limited to ten seconds. It omits effects, loops and scripted layers. DSP-VM instruments, effects, miniMIDI Sequencer projects and writing to cards are [future work](BRIEF.md).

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
