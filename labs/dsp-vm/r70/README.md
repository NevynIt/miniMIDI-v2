# R70 · Share the bus

**[Try A16 → A01 in the live model](https://ai.dweomyr.it/minimidi/dsp-vm/capacity.html)** · [660 budgets](results/capacity.csv) · [Swap trace](results/trace.csv) · [Assumptions](BUDGETS.md)

Keep **all 16 codecs selectable**. At a hypothetical 16-bit guard the two codec lines fit **five stereo duplex pairs**. Switching one pair left four others playing. With 32-bit guards there are four pairs. With one Base playback writer and no ADC returns there are up to eight distinct stereo feeds, each potentially heard by several listeners.

**Start R62 with dedicated writers.** One Base plus two returns on the three existing rig wires, or plus three on the four-lane product. The fourth and fifth workers need a different arrangement. A model with a dedicated Base number and guarded shared returns fits five on the product. R39 and loaded electrical measurements remain necessary before testing shared outputs.

All new results are offline. No hardware, media, playback, firmware deployment or new data lines. Published 20 December 2026.

## Keep the patch playing

1. Open **16 Audio** with **16 bits**. A01–A05 have slots. Tap **A16**. The full request changes nothing. Choose **A01** to yield its slot.
2. Watch pair 1 become quiet, then pass to A16. All other offsets stay fixed. Tap an active tile alone to release it, then any idle tile to fill the vacancy.
3. Enable **Lose release ACK** and repeat. The planner holds the old reservation. Even a silent sample cannot prove the driver is off. Reset simulates a newly verified inventory.
4. Switch to **8 Audio + 8 Processing**. Try **D0 frame number** at **32 bits**. Six compute returns and four codec pairs fit the sketched layout simultaneously. Switch to **Dedicated writers** to see how much depends on sharing.

The [replay](replay.cpp) rotated through every codec in both inventories, at six guards and two setup lengths. Each test first requested one pair too many where possible. It used the real R22 mono render on the left and a numbered source and frame on the right, packed at the planned bit offsets. It checked the guard bits, source identity and samples against an unchanged schedule through the gap plus a block on each side.

| Outcome | Digital check |
|---|---:|
| Full requests refused without changing ownership | 272 |
| Successful replacements | 272 |
| Failed proof branches held, old or new writer | 544 |
| Other stereo pair-frames compared | 315,392 |
| Incorrect or missing pair-frames on those routes | 0 |

[Cases](results/swaps.csv) · [Trace](results/trace.csv). Each trace row has a fresh ticket scoped to one test run. Times are absolute 48 kHz frames. The old writer is off at `offFrame`, the new one starts at `onFrame`. The quiet interval is **96 or 288 frames (2 or 6 ms)** under the two setup assumptions. Actual hardware switching time is unknown. Stale tickets, double requests, early or off-boundary activation and missing proofs are tested separately. The held state represents an unknown driver. The other routes can continue only if it remains confined to its existing offset.

## R62 handoff

The Base is extra. Each Zero stands in for one worker. The counts below reserve no other USB peers. Columns show the number of admitted stereo returns. The numbered alternative uses a dedicated D0 with the remaining lines shared at 32-bit guards. The last two columns concern the requested parts before admission.

| Zeros requested | Dedicated, 3 lines | Dedicated, 4 lines | Numbered, 3 lines | Numbered, 4 lines | FM voice slots | Clipped frames |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 1 | 1 | 1 | 1 | 12 | 0 |
| 2 | 2 | 2 | 2 | 2 | 24 | 0 |
| 3 | 2 | 3 | 3 | 3 | 36 | 0 |
| 4 | 2 | 3 | 4 | 4 | 48 | 22 |
| 5 | 2 | 3 | 4 | 5 | 60 | 118 |

If B and C already own dedicated returns, that leaves **zero** extra on three lines or **one** on four. Physical R53 identity, power, attachment and worker timing remain open. No number here qualifies an additional board.

[Score](results/score.csv) replays R22's 3,300 × 32-frame Fixed16 FM parts A, B and C, then repeats them coherently in that order. The three-part sum matches the RP2040 capture, digest `96b9018b`, peak 23,654, first sound at frame 19,297. Recorded R22 used one local part and two remote mono returns. The five-part sum peaks at 40,294 before clamping. **Reduce gain before the final PCM16 conversion.** About 1.8 dB suffices for that take. A conservative repeatable test can divide the widened sum by the number of active parts. The simulated part counts measure gain stress, with no inference about achievable real-time polyphony.

**Next measurements for the R62 owner**

- Start at one worker after R53. Keep D0 for Base. Count existing peer reservations first. Require R39 and renewed electrical checks for any shared output. Keep unqualified boards isolated.
- Run the [same score](../spread/spread.hpp) at each available count with the original 32-frame blocks, lead +2 and 48 kHz. Record mix peak before clamp, digest, worst job against 666.67 µs, missed grants, CPU and DMA contention, SRAM and current. Record loss during sustain and rejoin under a fresh lease.
- Before a codec swap measure timing, high impedance and isolation of **every** attached output including inactive ones. Compare unrelated PCM against the reference through a successful swap and a missing acknowledgement. Measure the actual interruption and startup rail load at the farthest board.
- Keep requested, admitted, physically observed and projected counts separate for R63. The [calculation sheet](BUDGETS.md) lists assumptions to replace with measurements.

## Reproduce

From `labs/dsp-vm` on this Labs clone, using the completed local Git objects listed in [the evidence notes](BUDGETS.md), C++20, Python 3, Node 22, Emscripten, Pico SDK and Arm GCC. The first three commands generate new outputs only under the ignored `build-r70/`. The last two refresh and verify an existing lab build.

```sh
bash r70/replay.sh
bash r70/firmware.sh
bash r70/web.sh && node r70/parity.mjs
python3 tools/web_assets.py
node tests/demos.cjs http://172.28.0.2:8101/
```

For a clean web build run `bash tools/web.sh` instead of just packaging assets. If no server is present, run `python3 -m http.server 8101 --bind 0.0.0.0 --directory dist`. Use the container's actual IP for the browser checks. The lab's existing server stayed in place.

## One firmware

[The same C++ planner](plan.hpp) runs in the browser via WASM, in native tests and in the integrated Studio command handler. [The overlay](overlay.py) targets an isolated archive of the complete R08 Studio at `68a258cb8d291e708386e02ea72895a77140dd26`. It adds a simulation under the existing score command dispatcher. It never writes a pin, touches the active audio graph or grants a physical lease.

| Full Release link | Flash delta | Static SRAM delta | Remaining span to stack limit |
|---|---:|---:|---:|
| Pico 2 · RP2350 Arm | +1,720 B | +40 B | 336,540 B |
| Pico · RP2040 | +1,768 B | +40 B | 70,088 B |

[Map totals](results/arm.csv) include alignment and copy-down. The remaining span precedes heap use, queues and new transport buffers. The planner itself uses fixed storage. Arm GCC 12.2.1, SDK `bddd20f928ce76142793bef434d4f75f4af6e433`, Studio Fixed16 with 32-bit phase, `band.cpp` at `-Os`. Both firmware images were linked only. The integrated host test passed with the existing mixer, MIDI, project, autonomous playback and six-voice checks. WASM matched [the Studio reply](results/studio.json) and all 660 native rows. Release and ASan/UBSan runs matched byte for byte.

In the integrated host test, a fresh **score capacity 8 8 16 0** sets workers, codecs, guard and layout. Send **score select N 0** for N from 1 to 5. Selecting 8 without a victim returns Full. **score select 8 3** proposes replacing 3. Use the returned ticket T with **score released T 1** then **score arm T 1 96 1**. The last three fields are simulated proof, elapsed frames and transfer count. [Snapshot format](snapshot.hpp) · [Result codes](plan.hpp).
