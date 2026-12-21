# R48 · Frame rehearsal

[Open on Labs](https://ai.dweomyr.it/minimidi/virtual-rig/r48/) · [Saved PCM and ownership](results/expectations.tar.xz) · [Event order](results/events.csv) · [Exact comparisons](results/summary.json)

**A missing release can sound perfect.** Removing the C5 release before encoding changed zero samples across all four tracks. The receiver still held C5 for 1,922 extra slots, about 1.28 seconds. Keep the note state alongside the audio in R63.

## Try it

1. Open **Frame rehearsal** from Virtual Rig. The two computers both play C4. PC 1 moves from USB to TDM. Select the late USB release in the event log. Both C4s survive. The genuine release at slot 2210 leaves only PC 2 playing.
2. Select **Lost PCM frame**. All three historical signals go to zero at frame 70317. Jump to the delayed repeat to see the last affected sample. A lighter trace shows the comparison.
3. Compare **Lost MIDI frame** with **Missing note-off**. Both leave C5 down. Only the damaged packet fails its check.
4. Choose **Stuck C4**, press **Panic here**, enter frame 76800 and choose **Resume here**. At frame 79200 PC 2 has a fresh D4. Compare the **Panic and resume** preset. Reset restores the selected scenario.

The page contains the WASM, score and fonts. **Enable sound** previews the selected mono render. **Play track** repeats it at 48 kHz regardless of cursor zoom. Excess leading silence is skipped and playback gain is limited. **Mute sound** cuts the output immediately. Run moves a separate cursor. Save WAV exports the original samples. The offline copy runs in Chromium without a server. Its Labs index link needs the hosted origin.

## Reproduce

Run from the checkout root in the Labs container. The build reads the [pinned R37 inputs](inputs.json) from matching local files or the local Git object for Audio Buffers commit `827357d5287d2acb5d210ab2d373a57d53906498`. A missing or changed input stops the build. No fetch is required.

~~~sh
make -C labs/virtual-rig/r48 check arm sanitize
make -C labs/virtual-rig check-hosted
~~~

`make -C labs/virtual-rig/r48 bundle` builds `labs/virtual-rig/build/r48/Rehearsal.html`. To start the full workbench when port 8106 is free, run `make -C labs/virtual-rig serve`. The server loads a startup snapshot. Run `cd labs/virtual-rig/r48 && node browser.cjs --live` for the read-only lab check. The browser test uses Chromium with audio disabled. It checks the standalone download, ten scenarios, sample and ownership exports, 320–1366 px layouts, and both click and keyboard navigation through a local index fixture. No external login is tested.

The native, WASM and Arm builds use [the same C++](replay.cpp). Three R37 nodes have independent state in one module, with a separate set of staged wire images per writer. All three receivers must reconstruct the same logical lane. The test compares every byte of 75,000 WASM observations against native C++, including all lanes, flags, events, held state and PCM. The native executable shares the algorithms. The retained R37 decoder and physical witnesses provide the independent baseline. `make record` in this folder deliberately replaces the saved expectations after verification. Normal checks leave them untouched.

## What matched

One zero-based slot spans 32 frames at 48 kHz, or 666⅔ µs. A produces the two scores. B applies slot k and stages dry channels 2 and 5 for k + 3. C returns channel 3 another three slots later, with a 9/16 repeat after 375 slots. Channel 0 carries grants. Numbered pilots expose missing writers even during silence.

The five-second baseline matched all 3,840,000 projected 16-bit lane words, all 720,000 historical PCM samples, every Switchback key set and the flags and two fingerprints in all 22,500 retained board records. The 24 raw witness blocks match byte for byte. The complete projected lane is a reconstruction. The physical evidence covers those windows and per-slot checks. R37 measured a peak 538 µs job on B in its RP2040 setup. R48 adds no physical timing measurement.

| Case | Decisive observation |
| --- | --- |
| reference | Seven accepted changes. C absent in [1400, 1632). Grant 1 rejected at 1610. Grant 3 accepted at 1620. C returns with echo sample −1537 at frame 52224. Management moves B to C at slot 2197 with D4 and A4 still down. |
| frame | Zero all 16 positions of frame 70317 without moving later frames. Dry, echo and Afterglow change there. Echo also changes at 70413 and 82413. |
| grant | Zero the renewal at 1620 + 6 frames. Preparation fails at 1629. All writers expire at 1632. B retains D5 even though the lane is silent. R37 has no automatic renewal retry in this run. |
| midi | Zero frame 47684. B rejects both batches and skips the next render for 1493. Dry changes in 53 samples, Afterglow in 2,721. |
| missing | Encode an empty, valid batch in slot 1490. C5 differs until its next attack at 3412. No PCM difference or packet alarm. |
| pair | Two independent 90 3C 60 messages at 2160. Move PC 1 at 2197. Gates go 3 → 2 → 0 at 2160, 2210 and 2240. |
| stale | Old USB attack and release rejected at 2199 and 2201. Same serial on TDM rejected at 2204. Two attacks and two releases applied. PCM matches pair exactly. |
| pedal | PC 1 sustains its release at 2210. Detach at 2220 clears that source alone. Reattach at 2225 rejects a delayed old-generation attack. |
| stuck | Drop PC 2's 80 3C 13 at 2240. C4 survives the rest of the take, including attacks on other keys. |
| panic | Silence all four taps over [2260, 2400), including the staged slots, delay and pedal state. Ignore new music until explicit Resume. Reject old work at 2401 and play D4 at 2475. |

A one-slot Panic at 597, 598 or 599 also discards D4 due at 600, including work staged just before Panic. Resume at 597 allows that attack to be prepared fresh. A grant and route change during Panic still applies. These checks cover local model outputs only. They exercise the [Panic policy](../../orchestration/docs/adr/0002-stop-at-handoff.md) without sending external silence requests. The retained Afterglow score ends with six gated voices. Ending a five-second capture never acts as Panic.

## Shared firmware and R60

Use [Receiver](ownership.hpp) at the logical instrument boundary. Resolve a stable source from the original endpoint and cable. Stamp one ordered nonzero 32-bit serial **before** the USB/TDM fork. Route generations travel with the queued event. Preserve the serial high-water mark across a move. Detach clears only that source and invalidates its generation. Panic and Resume each fence pending work again. Rebind before counter wrap. A delayed or out-of-order serial at or below the high-water mark is discarded. Raw MIDI by itself cannot identify mirrored events.

A voice belongs to source, MIDI channel and key. A repeat from that same owner retriggers in place. The other computer can own the same pitch. Sustain is per source and channel. Full capacity rejects a new attack. The eight-voice [sine instrument](instrument.hpp) has a separate synthetic tap on the shared timeline. The test supplies identity, serial and route metadata at the receiver. It does not allocate new R37 words or measure a USB path. R60 must preserve those identities through routing and confirm correct behavior with its real transport. A truly lost release requires an explicit recovery such as detach or Panic.

| Arm compile check | Receiver and instrument text including tables | Data + BSS | Three-board replay text | Replay data + BSS |
| --- | ---: | ---: | ---: | ---: |
| RP2040 Cortex-M0+, soft | 1,860 B | 196 B | 13,118 B | 99,348 B |
| RP2350 Cortex-M33, softfp | 1,840 B | 196 B | 12,670 B | 99,348 B |

GCC 12.2.1, Thumb, −Os. These are relocatable object sizes, excluding startup, stack and library linkage. The [consumer](fit.cpp) needs 68 bytes of owner state and 128 bytes of oscillators. Leave those and imminent audio in internal SRAM on either stock profile. The three-board model includes three complete nodes and one 1,604-byte observation.

The capture model reserves a 16 KiB internal rolling tail for either 264 KiB or 520 KiB SRAM. A modeled 8 MiB PSRAM bank holds all 1,920,000 bytes of four-tap PCM. The external writer queues four blocks and drains up to two per slot after enqueue. Withhold service for eight slots at handover and five diagnostic blocks drop. The tail, rendered PCM and musical state still match. No external memory, flash or SD traffic is needed by the receiver. Actual contention, linked firmware fit, clocks, pins, electrical non-overlap and device recovery remain unmeasured.

## Compare R63

Extract the archive for ten `.s16le` and ten `.csv` files. The standard-library comparator reads the archive directly and reports the first mismatch. For example, from this folder after running `make check` use the following commands. Substitute the corresponding aligned R63 files later.

~~~sh
python3 compare.py stale --pcm ../build/r48/cases/stale.s16le --owners ../build/r48/cases/stale.csv
python3 compare.py missing --owners ../build/r48/cases/missing.csv
~~~

PCM is signed little-endian 16-bit, 240,000 frames in Switchback dry, C echo, Afterglow dry, two-PC order. For one raw mono stream add `--tap switchback`, `--tap echo`, `--tap afterglow` or `--tap pcs`. WAV exports carry a separate 44-byte header. Compare from frame zero with no gain adjustment or resampling.

Ownership CSV spans [start_slot, end_slot) without gaps. Use the same fields for dense one-slot rows. Assigned and present cover channels 0 through 15. A dash means absent or empty. Flags follow R37. MIDI note lists use decimal keys. Gate, down and sustain masks use bit 0 for PC 1 and bit 1 for PC 2. State is sampled after the slot's input actions. The event CSV preserves within-slot ordering, including generation, serial, hex MIDI bytes and the resulting gate mask. The summary records SHA-256 per track and run. Its changed-note count compares Switchback keys, the Afterglow held count and both PC pitch sets. The comparator separately checks the full ownership CSV.
