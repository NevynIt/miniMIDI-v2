# R21 · Rehearse the three-board stack in WASM

**Use lead +2 for Switchback.** In this five-second fixture it leaves room for B’s extended job and returns the first wet sample four milliseconds after the score event. Lead +1 saves 64 frames across both hops and loses 62 sends under the same load. These results apply to the pinned RP2040 route.

[19 comparisons](results/cases.csv) · [498 ordered score rows](results/events.csv) · [Source pins](pins.json) · [Virtual Rig](../README.md)

## Open the workbench

[Open Stack rehearsal on Labs](https://ai.dweomyr.it/minimidi/virtual-rig/r21/). **Enable sound** previews A’s selected mono return. Use **Play return** after changing the setup. The output gain adjustment and removal of excess leading silence apply to playback only. **Mute sound** stops the preview immediately. Scan remains a separate visual cursor.

From the checkout root run the following. Build products stay in the ignored lab build directory, separate from the playable web tree.

~~~sh
make -C labs/virtual-rig/r21
make -C labs/virtual-rig/r21 check arm sanitize
~~~

Open **labs/virtual-rig/build/r21/Stack.html** directly in desktop Chromium. All three engines, inputs, fonts and the APC feedback decoder are inside that file. No server, worker connection, playback library or device permission is required. The miniMIDI link targets the authenticated Labs index when hosted. An exported file has no local copy of that index.

1. Enter slot **600**. In Event order, jump from A’s first D4 to the B dry and C echo receipt slots. Zoom to 8 ms to see the individual samples. Visit slot **3225** to inspect Note Off before the same-pitch retrigger.
2. Select **Slow synth B** and lead **+1**. The first changed dry block is 662. Compare +2. Use **Drop a release** to see a held key with an unchanged waveform.
3. Choose **Restart echo C** at +2 and inspect slots 1400, 1632, 1725 and 2007. Compare **Stale grant to C** and **Restart synth B**. Choose **Tab replay** to substitute the R10 phrase.
4. Change the dispatch waits under **Queue delays & bus load**. Select the expanded board profile, then uncheck **8 MiB PSRAM fitted**. The host can inspect the whole run even when the simulated capture ring holds only its end.

**Scan** moves the cursor once using display time. It stops on hiding the page. Changing settings recomputes the complete run from a fresh start. **Save trace** exports CSV event rows only. Counters in the three panels accumulate through the cursor. Job + wait shows the current slot. Run evidence covers all five seconds.

## Model and references

[Peer](peer.hpp) wraps the original [Audio Buffers node, voice, echo and diagnostic marker](../../audio-buffers/src/engine.hpp) from 79af7e0. The [driver](model.mjs) instantiates the same import-free module three times with independent linear memories. It copies whole packed 1,024-byte lane images between peers. A sends D0 MIDI. B publishes mono D1. C sends D2 with echo and bypass. Each peer checks the other two lanes. Only the diagnostic view joins tags to MIDI. The fourth signed 16-bit word in the capture is a tag. It has no signal output route.

One zero-based slot k covers frames [32k, 32k + 32) at 48,000 Hz. A job consumes k after its last frame, targeting k + 1 + lead. The three peers share a lead to preserve R02 header validation. Each has an independent 0–1,800 µs wait after input completion, followed by service when the preceding job has finished. The model uses six ticks per microsecond, 4,000 ticks per slot and a 375-tick guard. A job finishing at or beyond the guard keeps the previous eight-slot ring entry. Receivers reject the stale timestamp. This model assumes clock lock and excludes DMA prefetch, USB scheduling, oscillator drift and the cost of displays.

| Lead | First dry / wet offset in frames | Ordinary hardware digests matched | Loaded hardware digests matched | Loaded B misses per take |
|---|---:|---:|---:|---:|
| +1 | 64 / 128 | 4 / 4 | 3 / 3 | 62 |
| +2 | 96 / 192 | 4 / 4 | 3 / 3 | 0 |
| +3 | 128 / 256 | 4 / 4 | 3 / 3 | 0 |

The [R02 measurements](../../audio-buffers/docs/results/README.md) used YD-RP2040 boards at 120 MHz. Each of the 21 saved SHA-256 values covers all 240,000 interleaved frames. Matching +1 under load means reproducing its damage. All 14 fields in both 7,500-row slot traces match. The [native driver](native.cpp) traverses the boards in reverse order. Its four taps and selected mono return agree byte for byte with WASM in all 19 cases. Six R02 cases also match the original renderer and its contiguous reference checks. The score and instrument are shared, so this cannot identify an error common to the synth implementations.

- At +2 the note in frame 19,200 reaches dry at 19,296 and both C outputs at 19,392. The first repeat is at 31,392. The score has 24 attacks and 24 releases. The return tags identify source slots and on/off counts. Within-batch order is checked at B against the score. It cannot be inferred from aggregate physical tags.
- Ordinary model service uses R02 maxima of 132 / 214 / 111 µs. Slow B takes 860 µs every 120 jobs starting at k = 60. The retained physical maximum was 867 µs. Actual per-job durations are unavailable. At +1 B still applied all 48 messages. Three attack and four release reports disappeared at both taps. Dry, bypass, echo and marker differed from clean in 731, 731, 1,457 and 70 samples respectively, with 2,204 distinct frames affected.
- Dropping D0 at 1490 loses C5’s release before B. Its gain had already decayed away. The model retained the key until retrigger, changing 3,848 tag samples and zero selected PCM samples. No corrective events were generated.

### Restart and epoch

The [R23 log and constants](../../stack-boot/r23/README.md) at bc17b94139ff describe a cooperative withdrawal with clocks retained. Here the driver replaces B or C with a fresh WASM instance before producing target slot 1400. Already published images remain on the bus. A sends the checked grant at 1620. The replacement accepts only the matching role, epoch 2 and boundary 1632. A checks the epoch on incoming wire images. The recovery service assumption uses R23 peak jobs of 111 / 192 / 83 µs.

- C’s lane is invalid for 232 slots. A uses its own hop-delayed copy of B for 325 slots, selects wet at 1725 and sees the first fresh repeat at 2007. The retained physical digest of 67,200 mono frames in slots [600, 2700) matches exactly. All 240,000 model samples also match an independent splice of the uninterrupted dry and wet signals. Cleared tails change 11,448 samples and replace 4,495 nonzeros with zero. Longest silence in [1400, 2100) grows from 1,477 to 6,527 frames.
- In simulation a stale grant keeps C out for 6,100 slots. Losing B cuts C5, skips the release at 1490 and misses D5 at 1537. The later D5 release still arrives. No chase occurs. The next fresh attack is F4 at 1912. B applies 23 attacks and 23 release messages. If A misses its send deadline, the grant itself can disappear.
- Only the retained C withdrawal window has a physical comparison. Instance replacement models state loss, with neither electrical reset nor clock resynchronization.

## Browser ports and visual outputs

The [R10 dispatch log](../docs/browser.json) at d9d3690 drives A through the generated tab score. Each target is relative to the first due timestamp with a 19,200-frame pre-roll. All offsets are exact multiples of 32 frames. Original sequence numbers resolve ties. The test compares all 18 Play → Voices triplets and 18 Lights → Pads replies with the retained target offsets. It also checks the actual R10 port validator and [phrase](../web/three/phrase.js). The virtual feedback view waits for C’s tag. At +2 that adds 192 frames. The original [browser trial](../docs/results.md) measured p95 absolute interval error of 1.5 ms at Voices and 1.7 ms at Pads. Those figures describe browser callbacks and are kept separate from wire time.

The [R09 feedback decoder](../../apc-emulator/web/apc-key-25.js) at eb2dd74 consumes palette writes on port 1. [R20 observations](../../apc-emulator/hardware/README.md) at 8195e92 supply static optical comparisons only. The build aligns 117 paired records with their named states and checks the four corners, all 40 isolated pad positions and selected clear cases. On the observed panel Note Off left the tested lights on. The isolated RGB range command showed no visible response. Use palette Note On with colour zero for clearing, such as decimal 150, 17, 0. Scene 1 and transport lamps remain uncertain. No performance recordings or images are inputs.

The B readouts use the [observed dimensions and pixel count](../../probe-hub/docs/quiet-bench-results.md). A 128 × 64 canvas shows the application state and incoming dry trace. The 22-pixel level indicator is driven by the returned dry peak with index 0 at the right. C shows the latest returned pad state. A missing receipt may leave a lamp on. These simulated views do not measure display service time, colour accuracy or light latency.

## Resource assumptions

| One peer | Internal SRAM | PSRAM | Four-channel diagnostic ring on A | Retained frames |
|---|---:|---:|---:|---:|
| YD-RP2040 · Cortex-M0+ · 120 MHz reference | 264 KiB | 0 | 125,696 B internal | 15,712 |
| RP2350 · Cortex-M33 · nominal 150 MHz | 520 KiB | 0 | 387,840 B internal | 48,480 |
| RP2350 · Cortex-M33 · nominal 150 MHz | 520 KiB | 8 MiB planned | 1,920,000 B external | 240,000 |

Per-peer internal allowance is 37,920 B of state including delay history and staging, 24,576 B for three eight-slot rings, 8,192 B stack and a chosen 65,536 B reserve for code and other runtime state. A adds 8,212 B for the diagnostic queue, totalling 144,436 B. Internal-only capture uses the remaining whole 256-byte slots. The external option moves the entire diagnostic ring to PSRAM. All three profiles retain the same active state internally. The test writes and verifies each surviving slot and removes the external bank to check exact stock fallback. The full five-second host trace, JS arrays and WASM linear memories are outside this model.

The R02 digital image occupied 44,596 B of flash and a 121,756 B SRAM span before stack. Those are historical linker figures. R21 writes zero capture bytes to flash or SD. The Arm check compiles one peer as a relocatable Thumb object. M33 softfp has 4,924 B text and M0+ soft has 5,044 B text, both with 37,920 B BSS. This omits linking, the runtime and peripheral drivers. No target clock, PSRAM chip, memory bus throughput or scheduling performance was measured here.

The profiles hold job times constant. An optional synthetic collision every 120 jobs delays A by 180 µs for flash and 180 µs for SD, plus 240 µs when PSRAM participates. At lead +1, A’s worst elapsed time rises from 132 to 492 to 732 µs, with 0, 0 and 62 missed sends. None carried a scheduled note. Lead +2 covers all three cases. At lead +1, B’s 214 µs ordinary service fits with 390 µs extra wait and misses with 391 µs. This sharp boundary is a property of the specified guard and deterministic model.

## Reproduction and handoff

The [input manifest](pins.json) records exact producer commits and digests for 23 local inputs. R10’s original root JS files now live in web/three with identical bytes. A mismatch stops the build. The standalone file embeds the Sequencer fonts with their notices and the APC component with the GridPico MIT attribution. The [browser checks](browser.cjs) open the file offline, block media and device APIs, disable output, exercise faults, receipts, controls and CSV export, then check widths 350–1366 px and the Labs link through in-memory fixtures. No live proxy check.

Tested on 20 December 2026 with Python 3.11, GNU Make 4.3, g++ 12.2, Emscripten 3.1.64, Arm GCC 12.2.1, Node 22.24, Playwright 1.51 and Chromium 134. Set EMS to the local Emscripten directory if different. The lab container provides Playwright on NODE_PATH. Use the r21 Makefile for this isolated task. The normal Virtual Rig suite exercises the playable application separately.

- [cases.csv](results/cases.csv) records the inputs, per-board late sends, rejected lanes, peak elapsed ticks, event counts, absolute onset frames, changes against the matching clean run and two digests. The first is dry, bypass, wet and marker interleaved as signed little-endian 16-bit integers. The second is selected mono for all 240,000 frames. R23_window compares just the retained window to digest 21a14f9608efba3e99fa25a0c20c2b20ea534f7ca37e537a1b21bc22d983d14a. The generated build/r21/verified.json includes this separate window result.
- [events.csv](results/events.csv) lists every scheduled row in the zero-additional-wait cases. Read by score, lead, fault, slot and order. The applied field is B’s receipt of that note. A −1 tag slot means A did not observe a corresponding block receipt. For example, in the C restart case the release at 1490 was applied and observed on D1 at 1493, with no D2 report. In the D0 loss case the same release was never applied.
- The [verification driver](verify.mjs) regenerates both CSVs and Make compares them to the saved copies. No raw PCM files are required. No hardware, bench, probe, audio devices, media, sound libraries or other rounds were used. The existing silent handback remains unchanged.
