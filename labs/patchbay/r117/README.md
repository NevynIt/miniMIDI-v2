# Room for four · R117

[Play on Labs](https://ai.dweomyr.it/minimidi/patchbay/r117/) · [Open a local copy](../web/r117/index.html) · [Integration handoff](HANDOFF.md) · [Routing and checksums](results/routing.json)

One chord, eight bars, four places to play. **Play tour** follows a D minor chord as the octave and room join, the rhythm section drops out and a bell answers. The two D4 indicators belong to separate players. Watch the clip let go while the keyboard keeps playing.

| Try this | Watch for |
|---|---|
| Choose **Double**, then **Charlie stays silent → Try change** | A, B and D reply. C misses the beat. The octave stays and the revision holds. |
| Choose **Quartet**, then **Charlie reboots → Try change** | Charlie leaves. The octave and bells continue. Selecting Print alone keeps Charlie out. Ask for the room again to bring it back. |
| Select **Listen to → Stereo print** and cross or isolate the cables | Each cable is mono. Main keeps the original sides. Change the monitor to **Alpha only** to follow the same dry performance. |
| Open **What passed** and choose **Play fault take** | The same eight bars encounter missing replies, lost sound, a stale edit, feedback, a reboot and a memory refusal. Download the events and wire messages there. |
| Press **Escape** | Panic clears the phrase and pending edit. A new Play starts from silence. |

The browser runs the simulation locally, including offline. It needs no device connection. It follows the shared Labs sound preference and waits for a gesture. Choosing a mix starts a manual take or takes over the running one. A manual edit aims for the first 500-block beat with at least 400 blocks of lead. Lab tests ran in muted Chromium with device access disabled.

## The score

Revision **quartet-1**. Interleaved signed PCM16 stereo at 48,000 frames/s. One block is 48 frames or 1 ms. Timing is zero based and the frame at the start of block k is 48 × k. The clock runs at 120 BPM. Every bar lasts 2,000 blocks. Alpha plays the dry part at once. Bravo and Charlie return audio three blocks later. Charlie crosses the sides and delays them 6,000 or 9,000 frames before that hop. Delta supplies note choices for Halo on Alpha.

| Bar | Block | Frame | Tour, in addition to dry Alpha | Print |
|---|---:|---:|---|---|
| 1 | 0 | 0 | Dry alone | Straight |
| 2 | 2,000 | 96,000 | Bravo octave | Straight |
| 3 | 4,000 | 192,000 | Octave and short room | Cross |
| 4 | 6,000 | 288,000 | Octave, short room and answer | Left to both |
| 5 | 8,000 | 384,000 | Long room and answer | Left only |
| 6 | 10,000 | 480,000 | Answer alone | Right only |
| 7 | 12,000 | 576,000 | Octave, long room and answer | Straight |
| 8 | 14,000 | 672,000 | Dry alone | Straight |

Keys press D4 at frame 28. Live's clip port adds a second D4 at 48,047 and releases it at 240,001. Keys release theirs under sustain at 720,001. Pedal-up at 738,047 clears the last held notes. The score injects 119 input events per take. Cable edits generate none. As in [R75](../r75/README.md) and [R77](../r77/README.md), source and event order matter. No missed attack is replayed. Each committed revision starts fresh worker state and drops any prior in-flight returns, even on a Print change. Alpha keeps its voices and clock throughout.

## What failed on purpose

| Block in the fault take | Expected and observed |
|---|---|
| 4,000 | Missing C vote. Revision 2 keeps A+B and straight Print. |
| 6,000 | All four agree. Revision 3 starts the quartet. |
| 6,400–6,403 · 6,650–6,653 · 6,690–6,693 | Missing C, missing B, stale D respectively. Only the affected samples go to zero. Each corresponding control sample block had signal. The other stems match the tour exactly. |
| 7,000 · 7,200 | Reject an old revision and a room feeding itself. |
| 7,999 | C restarts after voting. The change for 8,000 is cancelled. Only B and D remain eligible alongside A. |
| 8,400 | A fresh proposal with the observed generation readmits C at revision 4. |
| 10,000 · 11,600 | A missing D reply cancels the 10,000 change. The RAM check refuses the 12,000 edit at submission. |
| 14,000 | The quartet agrees to dry, revision 5. |

## Evidence

- [Trace](results/trace.csv) has state changes, bar edges and Halo hits. `heard` means a valid contribution including a written rest. `eligible` is the currently authorized subset of the committed optional layers. D4 masks use 1 for keys and 2 for the clip. [Bar checks](results/bars.csv) include channel peaks, gate inputs, losses and per-bar hashes. [Routing vectors](results/routing.json) include the six full PCM hashes per take and browser command outcomes. [Packets](results/packets.csv) give exact message bytes for seven exchanges.
- Native C++, WebAssembly in Node and offline Chromium matched for all 48,000 blocks, including the state, ownership and six PCM buffers in each. All **768,000 dry stereo frames** matched across the three takes. Peak absolute Main values were 5,063 dry, 6,065 tour and 6,247 with faults. There were zero reported input drops, zero clipped samples and no open gates or nonzero samples in the final block.
- [Unit checks](unit.cpp) exhaust 8 old mixes × 8 new mixes × 16 vote masks, all 24 full reply orders and all 16 stereo matrices against the Patchbay engine. [Worker checks](workers.cpp) exercise all four reservations. [Link checks](transport.cpp) run the R120 codec with a corrupted vote, invalid readbacks, damaged audio and Panic. [Sample checks](verify.mjs) independently recompute gain, cables and the room taps. Address and undefined behavior sanitizers passed.
- [Host timing](host.csv) used GCC 12.2.0 at -O2 on x86-64. Takes 0, 1 and 2 are dry, tour and faults. The slowest of 48,000 individual block calls took **82.868 µs** at tour block 9,619. None reached 1,000 µs. This includes scheduling and all simulated workers, excludes loading and output checksums and varies with the host. The three timed output checksums matched the native replay.
- [Arm link sizes](arm.csv) are bytes. For M33, controller and worker text were 3,104 and 1,848. For M0+ they were 3,588 and 2,024. Each had 4 bytes of initialized data, with 92 and 52 bytes of BSS respectively. Largest individual compiler stack frames were 192 and 176 bytes. These probes exclude the player, transport, HAL and audio buffers. They give no whole-firmware or call-chain maximum.

**Scope of the result.** [The rehearsal](demo.cpp) runs the existing Fixed16 APC Live player and Patchbay, with R99 Reed and Halo and the R98 NIGHT 8 bank. The keys, clip, Bravo pluck, Charlie delay, Delta answers, links, boot generations and resource envelopes are scripted. R104 and R119 workers, physical votes, DMA, board timing and free SRAM remain unmeasured here. R28 informs per-board budgets. Its earlier timing cannot establish the 48-frame deadline. The integration must supply observed generations and measured capacity. No hardware, physical output, microphone, capture, or SD access was used.

## Reproduce from the lab checkout

Run from `labs/patchbay/r117` with GCC, Git, Python 3, Node, Playwright Chromium, Emscripten and Arm GNU installed. [inputs.sh](inputs.sh) extracts the exact local Git objects into the ignored build directory. It does not read working files from another lab. The pins are APC Live and Sequencer at `7abeff13487f`, R98 at `afd6c8664313`, R99 at `81454abfb2fb` and R120 at `35957d078a68`. The bank is 64,648 bytes with CRC32 `bf5ab681`. Its license travels in the offline HTML.

```sh
make check arm sanitize
make timing
make browser
```

`make check` compares regenerated vectors with this checkout. `make record` intentionally replaces the reference files. `make arm` checks sizes with Arm GNU 12.2.1. `make timing` writes fresh, machine-dependent figures in `../build-r117/host.csv`. `make browser` opens the local HTML offline and checks the native hashes, controls, bounds on desktop and mobile, navigation and downloads. Set `EMS` if em++ is outside `/opt/emsdk/upstream/emscripten`.

For the existing Patchbay server on port 8109, refresh the local lab files and check both the served page and the full gallery with muted output.

```sh
make publish
R117_URL=http://127.0.0.1:8109/ node browser.cjs
cd ..
node tests/sound.cjs
```
