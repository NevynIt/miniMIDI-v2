# R89 · Change the patchbay view without changing the music

[Open Patch views](https://ai.dweomyr.it/minimidi/virtual-rig/r89/) from **Virtual Rig** or **Patchbay**. This separate session renders the C++ engine in WASM. **Enable sound** monitors the same 48 kHz Main L/R samples as the two waveforms. The browser schedules 1,024-frame stereo buffers with about 55 ms of initial lead. **Mute sound** disconnects the output and closes the context. Reset, Panic and hiding the page also stop the output. The next interaction with the patch can restart it if sound is still enabled. The routing model and counters run without audio.

## Try it

1. Start with **Audio → Banks**. Follow the selected Ember R cable to Main R. Leave C3 held on Ember. The output and input banks move independently. Select an output, then tap an input to toggle a cable.
2. Click **Add synth 6**. Nova has a MIDI input and two audio outputs. It joins unpatched. The revision changes from 1 to 2 with the same 17 cables. Switch views and banks. **Side effects** counts changes to the complete engine report during a navigation click.
3. In **Audio → Matrix**, tap **Ember R → Main R**. Now there are 16 cables. Check **Bundles** for the left half of **Ember → Main** and **Banks** for the missing right cable. Tap the half pair in Bundles to restore R. Glass → Print starts half connected, too.
4. In **MIDI → Matrix**, connect **Steps → Nova**. MIDI Bundles shows only the second member of Chords + Steps. In **Audio → Bundles**, connect **Nova → Main**. Watch its notes on the next two-second phrase.

A full bundle clears both cables on tap. A partial one fills just the missing member. The columns marked × cross the stereo channels. A MIDI pair connects two senders to one destination. The thin line in each scope shows 32 ms of Main, magnified for visibility.

Release held notes before cutting a MIDI route. An intentional disconnection can lose a release, and patching into a phrase can deliver an unmatched release. **Panic** clears voices and silences the digital buses. **Resume** permits new attacks. **Reset** starts the original five again.

## What stayed the same

The control keeps five synths in one stationary layout. Each case renders 192,000 frames at 48 kHz, with separate 32- and 64-frame runs. For each block [check.mjs](check.mjs) compares the native stream with the browser engine in Node, checks an independently constructed graph and ordered note list, tracks owners, then reconstructs both output buses from the 12 mono sources. All eight streams matched byte for byte between native and WASM, including the report, event receipts and wide PCM words. There were **zero unintended graph changes** in 27,000 projection reads, 25,650 with C3 held.

| Four-second run | Applied changes | Final cables | MIDI deliveries | PCM difference from control |
| --- | --- | ---: | ---: | --- |
| Five | Initial wiring only | 17 | 114 | Reference |
| Join | Add Nova at frame 69,632 | 17 | 114 | 0 of 3,072,000 channel samples |
| Cut right | Join, then cut 6 → 23 | 16 | 114 | Main R loses exactly Ember R, starting at frame 70,304 or 70,336 |
| Patch Nova | Join, connect 3 → 19 at 76,800, fill 20 → 22 at 80,000 | 20 | 122 | Nova L/R and their exact contributions to Main L/R |

Both join runs ended with 57 attacks, 57 releases, zero held notes, drops, orphans or clipped samples. The 9,000 join-only reads include all three views, both signal types and every bank combination. The cut was aligned to the next block boundary. It changed 111,231 Main R samples at 32 frames or 111,199 at 64 frames, with all other channels identical. Nova first receives Steps at frame 99,072, with 18,392 nonzero left and 18,385 nonzero right samples over the take. The other five synths and both Print channels stay exact.

The Chromium test clicks 51 actual navigation controls while comparing every block against a second, stationary instance. Three clicks occur during a two-owner C4 unison. For this comparison the test advances logical frames between browser paints. A separate pass leaves the animation clock running for user edits, join, both partial states, Panic, reset, export and responsive layout. Native tests exercise all 36 pairs, straight and crossed, invalid, stale, busy, offline and repeated edits, plus all 72 cables active together for a loop. The dense loop delivered 192 events, peak queue use 4 of 32, no drops, orphans or clips.

[Per-case results and hashes](results/report.json) · [Every delivered event](results/events.csv) · [Link sizes](results/targets.txt)

## Handoff for one firmware

Use [Rack](rig.hpp) with a single writer. Patchbay Fixed16 compiles both signal types into one plan. Each synth callback consumes the MIDI sink and renders the L/R jacks before the Main and Print sums. The same source links into the Pico harness, native replay and WASM. The browser only projects snapshots. The player names denote six transpositions and stereo balances of the R48 reference instrument.

- The engine registers 26 stable ports before the first submit. The first 23 **online** ports include the four buses. IDs 19–21 are reserved and absent until Join. Their availability and generations change together, without allocating or moving the other jacks. Capacity is fixed at six synths.
- MIDI senders 0–3 are Keys A, Keys B, Chords and Steps. For zero-based slot `i` the MIDI sink is `4+3i`, audio L is `5+3i` and R is `6+3i`. Main L/R are 22–23 and Print L/R 24–25. The report's bit `to` in `routes[from]` identifies one live cable. Pair mask bits 0 and 1 refer to the first and second members. Mask 4 means unavailable or invalid.
- Surface input is `change(action, from, to, expectedRevision)`. Submit once, publish at the next `advance(32)` or `advance(64)`, read back the active report. For example, after Join, `change(Cut, 6, 23, 2)` publishes revision 3 with `pairMask(5, 22) == 1`. A stale revision must be re-read. Navigation never submits. The view selection belongs to each surface.
- One frame means one sample per mono channel. A receipt carries a block-relative offset, source, destination, cable, status, key, value and outcome. CSV times are absolute frames from zero. Outcomes 1 and 2 mean attack and release. A held bit is indexed by key minus 48 for each slot and sender. Only this bounded channel-1 fixture is accepted. Report hashes cover ordered receipts and planar little-endian PCM16 in the listed lane order.

[Input pins](inputs.py) check local files. Chords uses 18 R10 voice deliveries at their recorded due offsets (`d9d369024bd5`). Steps uses the eight R11 events (`2c41fafc9cef`) from R19 (`af7300e19038`). Keys A and B replay the four R75 unison messages (`10cc08607de4`) on stable logical inputs. The transport move is excluded. Both C4s attack at frame 69,120. Keys A releases at 70,720 by velocity zero and Keys B at 71,680. Keys A holds the extra C3 from 0 to 182,400. The engine sources match the R06/R75 Fixed16 implementation. R48 (`731bd0779bee`) supplies per-source ownership and oscillator code.

## Reproduce from this directory

```sh
python3 -B inputs.py --source
make check
make sanitize
PICO_SDK_PATH=/opt/pico-sdk make arm
python3 -B memory.py | diff -u results/targets.txt -
make -C .. check-hosted
```

The optional `--source` check also compares the retained pair against the producer Git object. `make check` verifies the saved results. `make record` deliberately regenerates them. `make bundle` creates `../build/r89/Patch-views.html` with the fonts, licenses, engine and results embedded. Open that file offline. The Labs start command from the parent directory is `make serve` on 0.0.0.0 port 8106. Use `node browser.cjs --live` here for the container-address test of that service.

Chromium 134.0.6998.35 passed the disconnected file, isolated hosted preview and live service on the container address at port 8106. Each pass matched 3,072,000 samples and 114 deliveries. The hosted checks also verified both entry links, the Labs anchor by pointer and keyboard with a local index fixture, and rejection of requests for source files. A clean rebuild passed the existing room and R48 regressions. The external sign-in proxy was outside this offline test.

The Pico SDK `bddd20f` and Arm GCC 12.2.1 linked [one headless harness](firmware.cpp) for each board. Emscripten 3.1.64 produced a 30,655-byte WASM with 256 KiB linear memory. The rack is 46,664 bytes and the report 392 on both Arm builds. The static SRAM span includes vectors, data, padding and BSS. The balance below also reserves 4,096 stack and 2,048 heap bytes.

| Build | Flash bytes | Static SRAM bytes | Remaining SRAM bytes |
| --- | ---: | ---: | ---: |
| RP2350 Pico 2, Cortex-M33 softfp | 15,472 | 48,204 | 478,132 |
| RP2040 Pico, Cortex-M0+ | 16,112 | 48,600 | 215,592 |

The renderer requires zero PSRAM or SD. The optional 8 MiB RP2350 model could stage one 6,144,000-byte, four-second capture of all 16 PCM16 lanes, leaving 2,244,608 bytes before other reservations. Without that bank the renderer can stream blocks and omit the capture. The harness is a link check only. No board, audio I/O, physical deadline, SD contention, external memory throughput or listening result was tested. The browser advances sample time in bounded batches and slows in hidden tabs.
