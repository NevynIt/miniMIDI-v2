# R108 · Eight-bar replay

[Open the replay](https://ai.dweomyr.it/minimidi/virtual-rig/r108/) · [Bare-board source](board/README.md) · [Per-bar results](results/bars.csv) · [Owner masks](results/checkpoints.csv) · [Lamp packets](results/lamps.csv) · [32 comparisons](results/runs.csv)

Choose **Shift + Stop** and **Inspect Panic**. Switch from **Original R101** to **R101 + R100 fix** at the same frame. The scheduled releases change from four to zero. The waveform stays identical. **Inspect chord** on the full bank shows four held live keys over the recorded A4. Select any bar or mixer event to move there. The arrow keys on the waveform step by one sample. Enable sound and press Play for the local limited mono render. The page starts silently and requests no device access.

## Decision for APC

**Keep the R100 emergency path.** Native and WebAssembly match byte for byte in all 32 comparisons. The first difference between the two player revisions is the block starting at **672,096**, after the queued Play and Shift + Stop. R101 `Player::service` calls `Panel::stop`. Ordinary Sequencer Stop preserves committed releases. The synth, pedals, audible gates and sample voices are already clear, yet `seq.scheduled()` and `seq.voices()` both read four.

| Frame | Original R101 | With R100 |
| --- | --- | --- |
| 672,096 | Four pending releases, zero held owners | Both internal counts zero |
| 676,980 | Bass 43 then Reed 69 reach the mixer. `Music::sequenced` ignores the Kit timing release. | No deliveries |
| 716,400 | Pad 55 reaches the mixer | No deliveries |
| 792,000 | Fresh Play accepted, then Panic restored | Same |

R100 `Sessions::panic` temporarily disconnects the Sequencer callback around `seq.panic()` and restores the callback. Use this path only for emergency cleanup. Keep normal Stop behavior. Check both counts immediately, zero sink deliveries until fresh Play and zero PCM from the cut. In both builds the ingress clamp beat the stale Play, discarded both full R97 digital buffers, refused 11 packets and gave 119,904 consecutive silent frames before the fresh Play probe. The probe is outside the saved performance.

## The eight takes

| Take | Bank | Mono CRC-32 | Peak | Mixer deliveries |
| --- | --- | --- | ---: | ---: |
| Full | bf5ab681 | 90fa9a81 | 14,658 | 204 |
| Truncated card | 3cc6d644 | 42bae1a3 | 14,257 | 204 |
| Truncated card and ROM | synth | cf8c37b8 | 13,510 | 204 |
| Panic | 3cc6d644 | 5a061003 | 10,876 | 172 original, 169 with R100 |
| APC reconnect | 3cc6d644 | 7c7f267f | 13,552 | 205 |
| Queue overflow | 3cc6d644 | 1431346c | 12,980 | 207 |
| Late answer | bf5ab681 | 90fa9a81 | 14,658 | 204 |
| On-time answer | bf5ab681 | 390e3ee1 | 14,658 | 208 |

* The player records Reed in the empty E clip at 120 BPM. Kit and Bass stop at 384,000. At 576,000 Kit 60 and 62, Bass 38, Reed 62 and Pad 50 arrive in that order. Recorded note-offs leave four live notes through frame 755,999. Pedal up at 756,000 clears them. Normal Stop at 768,000 begins a 24,000-frame zero tail. The full bank reuses one of four attack slots at 672,000. Both sampled runs trigger 74 attacks. Flash needs no steals.
* At 672,096 a simulated APC disconnect invalidates a queued note 75. Same-index remount changes session 17 to 49. All 55 lamp packets repaint in seven model calls. At 672,144 a fresh A4 survives both an old-token off and the recorded A4 off. The queue case instead loses packet 17, a pedal release. Replay 25 becomes 41. All 16 pending attacks are stale. Guest 19 still plays A4. No other queue loss, mixer drops, sequencer lateness, rails or limiter hits occurred.
* The R104 client gets a real in-memory composition from the held chord. A stale scene is refused. Arrival at 671,952 misses the strict one-block guard and leaves the full take intact. At 671,904 a valid reply is accepted once. Its duplicate is refused. The harness delivers D5 and C6 through the factory Guest → Pad route. This tests the deadline and routing. No I²C link, Delta hardware or Halo playback is implied.

## Replay contract

`build.sh` extracts only completed Git objects. R101 `3e51dc1857a76ee8c4a7ca0192a71ab9c0dfe433` supplies the actual player, Live panel, bundled R96, R97 and R99 sources, 16,252-byte flash bank, Patchbay and Sequencer. R106 `7fedc261542f8c77892100a190e8be594f8a26d3` supplies the gestures and independent CSV expectations. R98 `afd6c86643137193e262bf1ee7957ff1668a95de` supplies the 64,648-byte bank. R104 `2108a8d2c362fe6fe02c0d2c96c4b88bdf3174ba` supplies `halo.hpp`. Only the second player uses the header and patch from R100 `2fa0285b18d96fb6adcecb045dfd9ec2a7769eb1`.

The 48-frame pass uses `Player::drain` and `Player::render`, with the R106 cursor instead of the built-in SHOW. The 64-frame diagnostic calls the same Music renderer, splitting at every original gesture or fault edge and returning to the global 64-frame grid. We compare exact inputs, per-sample sink order, lamp changes, PCM and all state fields at common block ends. The remount paint finishes at 672,432 or 672,448 depending on callback cadence.

Native and WASM supply every stereo and mono sample, every input, ordered MIDI deliveries, all 55 initial packets plus changes and a fixed state record after every block. `compare.mjs` locates the first differing field, packet or sample. It checks R106 score and Panic rows, all 204 deliveries, 52 flash snapshots and every supplied full, flash, synth and Panic bar. The browser reruns WASM against embedded native checksums. `runs.csv` covers the tail. `bars.csv` covers the first 768,000 frames. Bank IDs are whole-file CRCs. R97 uses its digital ceiling of 32,767. Source masks use bit 6 for recorded Reed and bit 14 for focused live Reed.

## Reproduce from labs/virtual-rig

```sh
make check-replay
make check-hosted
# Optional host timing. CSV on stderr, raw trace discarded.
for pass in {0..7}; do REPLAY_TIMING=1 build/r108/stock "$pass" 48 >/dev/null; done
```

Use local Git objects, Python 3, GCC 12, Arm GNU 12, Emscripten 3.1.64, Node 22 with `node:zlib.crc32` and Playwright Chromium. `make serve` includes this page on the lab port. `build/r108/Replay.html` also opens offline. The board kit is available on the page and in `build/r108/R108-board-kit.zip`.

[One x86-64 run](results/native-timing.csv) measured drain plus render, excluding telemetry and fold. The longest of 132,000 blocks took 49,029 ns against a 1 ms audio interval. Scheduling varies. The test translation unit uses 183,680 B of BSS and 52 B of initialized data for both Arm cores before linking. Neither this object size nor host timing establishes target headroom. No board, DMA, real USB, physical control, SD reader or physical audio path was tested. All browser checks used muted digital sinks.
