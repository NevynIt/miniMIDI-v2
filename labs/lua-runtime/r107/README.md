# R107 · Afterglow

[Play Afterglow](https://ai.dweomyr.it/minimidi/lua-runtime/r107.html) · [APC integration and hand-play card](HANDOFF.md) · [Header](afterglow.hpp) · [Expected attacks](attacks.csv)

**Play 8 bars** takes 16 seconds. First use **Clip Stop**. Then choose **Blank only** and play again. Watch the Kit and Bass rows in bars five and six. For a live pass use **Play live**, hold D4, cue B, add sustain, release D4 and lift the pedal. Cue C and stop both parts. D brings them back together. The sound toggle is opt-in. The page uses the local player without MIDI or USB access. Each browser audition begins from a fresh factory state.

## Where the music comes from

[export.lua](export.lua) reads the original [R07 Afterglow score](../r07/afterglow.sqc) without changing it. It maps the three drum lanes to APC Kit pitches 60, 61 and 62, keeps the D4–A4–F5–D5–A5 call, and carries the original low note and octave at steps 0 and 10 through D, C, B♭ and A. This is a new 120 BPM arrangement of the 109 BPM piece. APC owns note lengths, synthesis, samples and effects.

| Scene | Bars | What changes | Attacks |
|---|---|---|---:|
| A | 1–2 | Kick and hat together. A D minor seventh phrase echoes the opening. Hold a live D4 before the change. | 42 |
| B | 3–4 | C in the bass and three-hit drum layers. A's Reed clip carries over. | 53 |
| C | 5–6 | The B♭ octave moves to Pad. Bell answers over two quiet Reed notes. | 15 |
| D | 7–8 | Syncopated Kit and A7. The last beat has no new attacks. | 41 |

[141 five-byte rows](afterglow.hpp) give 150 sequenced attacks because A's nine Reed notes play twice. The held live D4 makes 151. Playback needs neither Lua nor a computer. Scene E stays spare. The selector has one inactive Song in RAM to preserve edits. It adds no per-frame interpreter, timer or allocator. The owner rebuilds the sequencer when the player is stopped. Ordinary live scene changes keep using the existing next-bar mechanism.

## Reproduce from labs/lua-runtime

```sh
bash r107/export.sh          # Rebuild and compare both outputs, no APC dependency
bash r107/check.sh           # Native fixtures and the unmodified stock control
make r107                    # Also build WASM, compare PCM and write dist/r107.html
make r107-check              # Also run ASan, UBSan and muted Chromium
make r107-link               # Offline stock, second set and optional M1 links
python3 tools/web.py         # Refresh the studio menu once the studio is built
```

The exporter uses the checked Lua 5.4.8 archive in `vendor`. Run `bash r107/export.sh --write` to replace the two references after composing. The browser's **Lua exporter + score** download includes the score, Lua source, header template, outputs, patch and reproduction commands. [browser.py](browser.py) downloads it and checks a clean rebuild.

The tests use C++20 with Fixed16 and the R105 flash bank at `64061fdd9210dfe88fb06931cbe32bf4b68a3c8a`. [inputs.sh](inputs.sh) extracts the pinned Git object in `build-r107`. The web build also needs Emscripten, Node and Python with Playwright for browser checks. Set `PLAYWRIGHT_PYTHON` for another environment. The optional links use the lab's local Pico SDK, ARM GCC and cached USB sources, with R118 at `1fb5464c109c` and R117 at `8824ebaa0cff`. No device access or network fetch.

## Evidence and limits

- [Native](results/native.txt) · 48 frames per block at 48 kHz. The tap reads actual per-track MIDI at the patch outputs after Kit expansion. The CSV orders equal frames by track and layer. Live D4 and sequenced D4 coincide at frame 192000. Sequenced Note Off leaves the finger down. Key up at 204000 leaves pedal ownership until 228000. No Kit or Bass attacks in [384000, 576000) with the two Clip Stops. Blank only adds 38. Both tracks attack at 576000. Stop at 768000, then one second of digital zeros. Panic during the held transition stays latched through SHOW until fresh Play.
- [Browser engine](results/wasm.txt) · Five full native versus WebAssembly comparisons match every stereo sample. Afterglow with the embedded bank uses 109 sample attacks and zero steals. The synthetic fallback keeps every note. Stock has two sample voice steals in the existing player and retains its exact original waveform. One player completed Afterglow twice, Stock and Afterglow again with no sample differences. The [browser checks](results/browser.txt) use a disconnected audio graph and muted Chromium.
- [RP2350 link](results/link.txt) · 705 bytes of hit data and a 3,676-byte selector. Net additional flash 496 bytes and SRAM 4,176 bytes including code and linker layout. These are differences between whole builds. [Console integration](results/console.txt) also rejects a queued Stock phrase one block after selecting Afterglow.
- Offline only. No target load, deadline margin, physical key response or audible quality claim. The combined build belongs to APC. Validate stopped selection time and worst render block there before relying on a 1 ms hardware deadline.
