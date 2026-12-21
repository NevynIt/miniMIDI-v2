# R26 · Inspect a signal along a route

Open [**Signal inspector**](../web/inspector.html) directly in a browser. The single HTML file embeds the C++ engine as WebAssembly. Probe Hub’s static page also links to it as **Inspector**. No server, pairing, playback or downloads are needed to open the local file.

**Keep spectral analysis off the render path.** On this host, capture missed zero of 49,152 observed deadlines with collection enabled. Adding both spectra and the level calculations to the last job missed all 192 of those final deadlines. This was an offline experiment with a synthetic score and a memory sink. No shared bench, physical source, USB device, media, private recording or firmware was used.

### Optional browser preview

Select **Enable sound** to hear the current window. **Both** plays dry then wet with a 60 ms gap. **Δ** plays half the signed difference for headroom. The player starts with the captured samples, fades the edges and uses a separate instance of the same WASM module to extend short excerpts up to 16,384 frames (341 ms at 48 kHz). An entirely silent window in either pass stays silent. The second instance leaves the displayed samples, event list and analysis untouched. Select **Mute sound** to stop immediately. These browser previews were added after the offline R26 measurements and are outside the measured job.

## Follow one note

1. Select **First note**. D4 leaves A at frame 19200. Select its row and use the route buttons to follow the synth at 19296, return at 19392 and first repeat at 31392. These times share a 48,000 Hz clock. A distant jump takes another bounded window. The port filter stays in effect.
2. Select **Echo**. The first 224 frames precede the repeat. The aligned dry channel stays silent and 1,824 samples differ. **Retrigger** shows A4 off before A4 on at frame 103200. Both have a position in the same MIDI batch.
3. In **Chord**, click **263 clipped**. At frame 175736 the right mix reaches +33954 before saturation to +32767. Move drive from 4× to 1× and clipping falls to zero. At frame 175392 four return tags coincide with a repeat from a different source. Select each to see its origin.
4. Choose **CC burst**. The MIDI controller sends 96 extra CC74 writes from frame 175917, one per frame. The first 64 matching events survive and 48 drop. Filter to A’s MIDI controls for 64 retained and 35 dropped. Every write still reaches the processor. **Silence** tests an empty event table, zero samples and −∞ dBFS.

The cursor responds to pointer drag, arrow keys, Shift plus an arrow for a 32-frame step, Home and End. The start field takes an absolute frame. Resize the window around the cursor, choose a lane and switch between the overlay, either signal or their signed difference. The spectrum and meters cover the whole captured interval.

## Capture contract

The [recorder](capture.hpp) has one cooperative owner. Pass selected link values and matching events to it in frame order. It retains only one pair of PCM16 signals, one pair of signed control values, a wide pre-clamp sample and at most 64 events. Call `arm` with a half-open interval, `record` before `sample` for ties, then `finish` before reading. An incomplete interval, gap or duplicate sample prevents publication. Re-arming a busy window fails. A completed take stays frozen until explicitly rearmed. A slow reader cannot stall the renderer. There is no cross-core synchronisation contract.

The browser and native ABI call [`capture(first, count, link, lane, port, drive, flood)`](api.cpp). For example `capture(174976,4096,2,0,0,4,0)` yields 16 rows and 263 saturated samples. Calls reset and silently pre-roll the same five-second fixture. The browser accepts powers of two from 64 through 8192 within [0,240000). The standalone C++ recorder also accepts non-power-of-two lengths.

| Input | Meaning |
|---|---|
| Link 0 | Transport compares B direct with C bypass at the same instant. Expect 96 frames of offset. |
| Link 1 | C’s aligned bypass and echo return. One repeat at +12000 frames, scaled by 9/16. |
| Link 2 | Aligned bypass and A’s right mix after echo, controls, drive and saturation. |
| Link 3 | C echo and A’s right mix to isolate the drive stage. |
| Lane 0 / 1 | Colour / Pan. Target and applied value in units of 1/10000. |
| Port 0–5 | All, A score, B synth tag, C return tag, A controller, calculated repeat. Selection precedes the row limit. |
| Drive / flood | Integer 1–8 / boolean. These affect the synthetic mix. |

**Signal provenance.** [Switchback](../../audio-buffers/src/engine.hpp) at `79af7e0` supplies the actual score, three software nodes, packed links, synth and echo. The two hops each take three 32-frame slots at lead +2. The recorder decodes the score batch and expands stamped receipt tags from it. A tag identifies an original batch. A repeat is a derived position. Neither creates a new note. [Sweep](../../dsp-vm/r05/control.hpp) at `b7aeb688baa3` supplies the hold and 240-frame glide from [sweep-1](../../dsp-vm/r05/bindings.json). CC1 fans out and CC74 only moves Colour. This [local test mix](route.hpp) uses those values for `echo × drive × (1 + 4 × colour) × (1 + pan) / 2`, truncating once and saturating to PCM16. C’s echo gain stays fixed. The mix and controller gestures are synthetic additions. The [build](prepare.py) checks the source digests locally.

The design keeps Jill’s filtered target and bounded buffering ideas from `miniMIDI` revision `0554c951` (`src/mod_Stdio.h`, `mod_Stdio.cpp`, `App.cpp`, `module.h`). A typed fixed buffer avoids synchronous text formatting, allocation and recursive locking in the producer. Explicit completion matters because the original output flush is empty and the startup cache flush clears its contents.

**Readout.** [Analysis](analysis.hpp) runs after freeze. Peak and RMS use 32768 counts as 0 dBFS. A rail hit is exactly −32768 or +32767. A clipped output required saturation of a wider intermediate. The two single-sided FFTs use a periodic Hann window and coherent gain correction with DC and Nyquist counted once. Peak bin excludes DC. Spectral spacing is 48000/count Hz. No weighting, acoustic calibration or hardware identification is implied.

## Measured cost

20 December 2026 UTC, AMD Ryzen AI MAX+ 395 host. GCC 12.2 and Emscripten 3.1.64 C++20 with `-O3 -ffp-contract=off`, Node 22.24.0. The regular job processes 32 frames at 48 kHz, allowing 666.67 µs. Native steady clock and Node monotonic wall clock include the call into the engine. A checkpoint starts each 8,192-frame take at frame 174144. Both modes use drive 4× and the same output checksum. For each workload discard eight warm-up pairs, alternate off/on order for 48 pairs and time 256 individual jobs per take. Compare median paired differences of per-take medians. Freeze and analyse immediately after the final enabled job using a second timestamp from the same start. Exclude checkpointing, hashing the capture, DOM updates and charts from both measurements.

| Runtime · input | Median change µs | p99 off → on µs | Worst off → on µs | Final job with analysis, median µs |
|---|---:|---:|---:|---:|
| Native · chord | +0.0800 | 1.61 → 1.69 | 7.56 → 6.19 | 1043.055 |
| Native · burst | +0.0755 | 1.63 → 1.72 | 5.59 → 4.83 | 1048.445 |
| WASM · chord | +0.1195 | 1.85 → 1.97 | 5.28 → 157.115 | 1024.046 |
| WASM · burst | +0.1000 | 2.34 → 2.46 | 23.09 → 5.849 | 1022.356 |

All 98,304 individual render jobs met the deadline. The 157 µs outlier cannot be attributed to capture alone. The shared host can preempt jobs. As a sensitivity check, [the report](report.py) also counts jobs exceeding an artificial residual budget equal to each baseline p99. For example, leaving just 1.61 µs for the native chord raises that count from 112 to 1,766 out of 12,288. This models other work consuming the rest of the tick. It does not predict a device’s load.

**Memory.** Arm GNU 12.2.1, Thumb soft-float object builds for Cortex-M0+ and M33 agree on 99,356 bytes for the full recorder and 25,628 bytes for `Window<2048>`. The full recorder alone takes 36.8% of 264 KiB on RP2040 or 18.7% of 520 KiB on RP2350. The simulated three-node fixture adds 126,532 bytes. The browser’s separate 163,944-byte analysis workspace stays off the device. Fit the recorder to remaining internal memory before arming. No PSRAM, flash or SD traffic was simulated. Full firmware fit, core handoff, external memory latency, interrupts and board deadlines remain unmeasured.

## Reproduce offline

From `labs/probe-hub` in the Labs checkout, use the installed C++20, Node, Emscripten, Python, Chromium and optional Arm compiler. No sibling builds or running services are needed.

```sh
bash r26/check.sh                           # rebuild, verify, regenerate web/inspector.html
bash r26/measure.sh                         # Arm object sizes and fresh host timing in build/r26/
python3 r26/report.py --retained            # reduce the retained raw job times
```

[Checks](test.cpp) cover gaps, clipping, spectrum calibration, frozen readers, order, overflow, and an independent contiguous reconstruction of the two links over all 240,000 frames using the same synth. [Parity](parity.py) checks 23 valid captures and 10 invalid requests on native and WASM. Samples, event fields, loss counters and levels match exactly. Every spectral bin agrees within 1e−7 linear amplitude. [Chromium](browser.py) tests the local file and in-memory Labs prefix, keyboard return, controls, marker navigation and viewport widths 320–1440 with networking and playback disabled.

[Trace fixtures](results/traces.json) contain only synthetic request arguments, digests and counters. Each little-endian point is four signed 16-bit integers and a signed 32-bit raw result. Logical events hash two 32-bit frames followed by five bytes for port, order, status, key and value. [Timings](results/times.json) are reduced from [native](results/native.txt.gz) and [WASM](results/wasm.txt.gz) text rows. Each row has flood, trial, enabled, output checksum, capture checksum, combined final nanoseconds and 256 individual nanosecond durations. Fresh measurements leave the retained evidence intact.
