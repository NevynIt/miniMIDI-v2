# Pulse Reed · R128

[Play Pulse Reed](https://ai.dweomyr.it/minimidi/dsp-vm/pulse.html) · [APC preset and integration](HANDOFF.md) · [Reference renders](results/render.csv)

Select **Enable sound → Hold D minor**. Leave **Hear drums** off. Switch between Dry, Kick, Hat and Both. Turn off Auto beat and alternate **K** and **H**. Watch the attack count stay at three. **Play R99 take** restores the original five-second performance for comparison.

**Player recommendation** · Offer Both at 112 as an optional preset. Keep Dry as the boot setting until the complete player has board timing. The player can use the [first pin](HANDOFF.md) at `52143ad92919272cfdfd2dbd68297f288685b139`. The browser uses that same insert, compiled to WASM.

## What moved

The R99 sample mixer taps kick and hat after velocity and interpolation, before strip mute. The next frame uses the R27-style peak followers, even at a block boundary. With silent samples, no drum hits, or only the opposite route enabled, the isolated Reed stayed identical to Dry. MIDI arrivals alone do nothing.

| Sample | Body at preset depth 112 | Fifth and seventh relative to D4 | Change from dry |
|---|---|---:|---:|
| Dry | Original Reed | −24.486 dBc | — |
| Kick, key 36 | Pitch-tracked low-pass blend | −31.040 dBc | −6.554 dB |
| Hat, key 38 | Level and sample differences mix two phase-locked triangle harmonics | −17.442 dBc | +7.044 dB |

The [single-hit test](results/partials.csv) measures the pair relative to the fundamental at velocity 127, using a 4,096-frame Hann window starting 96 frames after the strike at frame 12,000. Across velocities 32, 64, 96 and 127 the first changed sample came 11–24 frames after the drum. The quietest hat barely moved the pair (−0.054 dB). Depth increases with strength. The measured harmonic ratio can also depend on phase.

Each voice keeps its own pitch, gate, original filter and sampled breath. The body stays dry for 1,152 frames, then fades into the effect over 384 frames at 48 kHz. Hat partials whose fundamental would cross Nyquist are omitted. The triangles are not band-limited. Each route is bounded at 1,016/1,024. The [trace](results/envelopes.csv) shows frame indices, mode, three 0–4,096 followers and the two Q10 wet amounts every 10 ms.

A pad, browser sliders and an accepted simulated Delta suggestion all replace the same two 7-bit depths. They slew by one per frame. R126's meter analysed eight 250 ms bins on one isolated kit bar with 8× gain in the analysis path only. The first stage bar yielded **127, 14**. The simulation demonstrates local control and calculation. It does not test a link or reserve a panel assignment.

## Evidence

- 24 combinations across two R98 banks, four modes (0 Dry, 1 Kick, 2 Hat, 3 Both) and three mixes. The four-second test holds D4–F4–A4 from frame 28 to 180,000 with alternating drums every 12,000 frames. It runs with and without the kit in the output. The third mix uses the original R99 score and effects.
- All 48- and 64-frame renders matched sample for sample. The original Dry checksums matched R99. Across the 24 renders the largest RMS shift was 0.036 dB, peak 8,856/32,767. No event drops. The original stage score keeps its one transient slot steal in every mode. The controlled chord has none.
- Voice and sampled attack state hashes matched Dry at 48-frame boundaries. Separate checks cover phase, held state, source identity, sustain and release through live edits, disconnect, quiet, crossed signals and silent sample data. Address and undefined behaviour sanitizer checks passed.
- [Browser checks](results/browser.txt) compare the four stage R99 checksums and the four isolated stereo renders with native C++. Three notes stayed held with three attacks through pad, slider and simulated Delta changes. Muted Chromium checked 1,280, 375 and 320 px layouts, sound gating, Panic and navigation.

## Cost and limits

Two [host runs](results/time.csv) and [repeat measurements](results/repeat.csv) used Linux x86-64, Ryzen AI MAX+ 395, GCC 12.2, C++20, `-O3`. Each row times `Music::render` for 20,000 blocks of 48 stereo frames after 100 warm-up blocks. Kit hits land at offsets 7 and 47 every 125 blocks. Sends are off. The test holds either three voices at 85 or sixteen at 55.

| Voices | Dry median, µs | Both median, µs | Both worst, µs | Both peak |
|---|---:|---:|---:|---:|
| 3 | 3.56–3.61 | 4.17–4.34 | 50.298 | 11,184 |
| 16 | 6.71–6.79 | 9.409–9.740 | 32.669 | 19,309 |

No block exceeded 1 ms in 320,000 trials. The worst active block was 80.648 µs (Hat, 16 voices). The largest host outlier was 296.471 µs (Dry, 16). No drops or samples above the 21,000 guard in the stress runs.

[Arm Cortex-M33 objects](results/arm.csv) with and without `APC_REED_COLOUR` differ by **+1,648 B text**, **+168 B BSS** including alignment, unchanged initialized data. The insert state is 164 B. GCC's static render frame grew from 400 to 408 B. These are object and single-function costs. The linked player, full stack, RP2350 execution time and physical Delta remain unmeasured. All work was offline and silent.

## Reproduce from labs/dsp-vm

[prepare.sh](prepare.sh) extracts committed inputs into `build-r128`. It pins APC R101 `3e51dc1857a7`, mMedia R98 `afd6c8664313`, DSP R99 `81454abfb2fb`, R125 velocities `d51f31f6a659` and R126 meter `637adb1599ea`. R27 `bdbcfed3cb58` provided the envelope approach. The sibling branches need no changes.

```sh
bash r128/check.sh
bash r128/cost.sh
bash r128/web.sh
python3 tools/web_assets.py
node r128/parity.cjs
# With the built dist/ served on the lab URL
node r128/browser.cjs http://localhost:8101/
node tests/sound.cjs http://localhost:8101/
```

The native check writes fresh results to `build-r128` and compares deterministic vectors. Timing varies. The web build needs Emscripten and the lab's other built assets. Browser checks use Playwright with audio muted.
