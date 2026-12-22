# R129 · Teach the band

[Play the gesture](https://ai.dweomyr.it/minimidi/lua-runtime/r129.html) · [APC handoff](HANDOFF.md) · [Example clip](learned.hpp) · [Local transport](transport.hpp) · [229-row trace](results/trace.csv)

**Play 28 s** follows the two-bar take from Afterglow A to D. Pick **Take over** to see a relative K1 turn win on the same step as a scheduled write. Pick **Disconnect** to freeze the editor loss under pedal. **Resume** advances to the next recorded Send and the local release. The preview uses the same Fixed16 player as the test. Sound needs an explicit preference and a user gesture.

**Record 2 bars** gives you four seconds. Move Tone and Send X. A completed take with any actual change replaces the tab's clip and loops over D. The sliders and buttons then act as local encoders. Try **Reverse** and move just K1. **Recall both** rejoins each curve on its next dot. To interrupt another take, move K6, choose **Sustain D4** and **Disconnect editor** before four seconds elapse. The tab keeps the previous clip until reset or reload. **Download clip** saves those 64 bytes. Stop or Escape abandons a draft. Starting a new loop loads a fresh instrument with the last completed clip.

## What runs

[turns.lua](turns.lua) prepares 36 relative encoder messages and exits. [export.cpp](export.cpp) sends them through the R107 panel. A zero move changes nothing, two edits share a cell and the strip clips K6 at 127. The 35 actual changes produce [34 occupied cells](results/turns.csv). The 2,400-frame hesitation illustrates the timing difference between a live edit and its sixteenth-note replay. The R93 lost-reply fixture checks the same observer against actual value 4 and stale peer value 6. Only the applied value enters the draft.

[gesture.hpp](gesture.hpp) stores 32 bytes of Tone followed by 32 of Send X. A byte is 0–127 or 255 for no write. A complete take swaps banks at the next two-bar boundary. During Learn the player suspends automation. An empty take, a clock gap or losing the writer leaves the previous clip intact. Stop and Panic also disarm automation. Empty steps hold the live field, and a seek visits just its destination. Reverse changes read order, leaving the phrase alone. The R107 adapter follows a 120 BPM transport with 48-frame blocks at 48 kHz. Playback needs no extra clock, polling task, Lua VM, file I/O or dynamic allocation. Two banks plus control state take 148 bytes.

## Results

| Comparison | Observed |
|---|---|
| A → D | First Reed note D4 → A4. The same 34 values replay on D. |
| Forward → reverse | Same note-event trace, different stereo render. |
| K1 at frame 600000 | 41 → 44 on a +1 turn. Scheduled 74 skipped. K6 reached 57. |
| Editor loss at 806400 | Tone 44, Send 106, original bank and local D4 preserved. Next Send 123 at 816000. Pedal up at 840000. |
| Interrupted → discarded | Identical stereo samples for all 28 seconds. Completing the second take instead publishes revision 2 and changes the render. |
| Interrupted → no draft | Live edits change the draft section. Both subsequent two-bar passes match the prior clip sample for sample, including the manual Tone pass and local recall. |
| Real tab closure | An independent native player received the link loss while both sources held D4. Guest released, local oscillator and pedal continued. 129 paired melodic gates. |
| Browser → native | All 229 checkpoints and 1,344,000 stereo frames match. 288 attacks and 128 paired melodic gates in the guided take. |

[Native comparisons](results/report.txt) also cover every draft cut, stale writes, an empty take, duplicate edges, invalid clips and one second of zero output after Panic. [The browser comparison](results/wasm.txt) checks live take replacement and the exported bytes. [The tab closure](results/close.txt) is a separate loopback test. Its close frame varies. It compares with a replay at that observed frame. The public page simulates editor loss inside the tab and stops if hidden. A synthetic key press and release in the same 1 ms block as another attack could lose the held note. The page gives the D4 tap 20 ms before key-up, tested on two exact onsets. The underlying player is unchanged.

## Reproduce from labs/lua-runtime

```sh
bash r129/build.sh           # Native player, generated header comparison and close fixture
make r129                    # Also WASM, Node parity and dist/r129.html
make r129-check              # Also ASan, UBSan, real tab close and muted Chromium
make r129-link               # R105 links with R107, then also the R118 console
python3 tools/web.py         # Refresh the menu after the existing studio build
make serve                   # Only when port 8108 is free
```

[inputs.sh](inputs.sh) extracts local Git objects for R93, R107 and R105 into the ignored build directory. Use a full lab checkout, C++20, the bundled Lua archive, Emscripten, Node and Python Playwright with Chromium. The optional links use the local Pico SDK, ARM GCC and cached R105 sources. No sibling checkout or target access is needed. The [Home pad adapter](travel.hpp) is opt-in. The [digital RP2350 link](results/sizes.txt) and [console combination](results/console.txt) verify compatibility with the pinned player. APC owns integration into the travel image. Board timing and physical link loss remain unmeasured.
