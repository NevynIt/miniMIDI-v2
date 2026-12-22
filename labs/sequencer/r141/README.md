# R141 · Tape relay

[Open Tape relay](https://ai.dweomyr.it/minimidi/sequencer/tape.html) from **Sequencer → Demos**. The first four seconds are already on tape. Enable sound when appropriate and press **Play**. Add the warm **Felt** chords, then the higher **Glass** reply. Solo Glass and return to the mix. **Undo** takes just the high part away. At half feedback the next Glass pass leaves the band further back. **Stop** closes playback and keeps the take.

For the failure rehearsal, undo to Felt, set **Next write** to **+250 ms** and add Glass. The duo survives. Try **+50 ms** to land the same reply successfully. Changing the board count resets the rehearsal to the rhythm section.

**Recommendation** — alternate two simulated storage workers with small buffers. A single worker also made the same recording with more memory. The small single-worker configuration ran out of write slots on this trace.

## The tape is the instrument

| Stereo pass | New note-ons | Peak voices → replay | Peak code | CRC32 |
|---|---:|---:|---:|---|
| Drums and bass → B | 40 | 3 → 0 | 9,206 | 4c869cdf |
| B + Felt → C | 15 | 4 → 0 | 11,094 | 03eae81d |
| C + Glass → B, separate file | 12 | 4 → 0 | 11,735 | 066690ef |
| Undo → C | 0 | 0 → 0 | 11,094 | 03eae81d |
| Half of C + fresh Glass → B | 12 | 4 → 0 | 7,223 | 3a831b74 |

- [Band](band.hpp) drives the existing mini::Sequencer at 120 BPM. The score is a live internal event sink feeding R68 drums and R25 Low, Felt and Glass. Two bars in 4/4 are 192,000 signed 16-bit stereo frames at 48 kHz. Block 4,000 starts tape playback at exactly frame 192,000. The first Felt and Glass attacks are at frame 6,000. The R25 A3–C4–E4 chord lands over D2 at 168,000.
- [Deck](deck.hpp) records one live turn, clears the pattern, destroys the current rack and plays one continuous turn with no notes, scheduled releases or voices. An observer checks all frames at print, on playback and in the sealed file. It computes the reference separately from the dry input and parent. R15 adds the old stereo sample **once**, at 10,000 basis points or deliberately at 5,000 with integer truncation. The dry performance has 1 ms attack and 10 ms tail fades at loop edges. The recorded parent never gets those fades a second time.
- Both channels had zero last-to-first code difference at the wrap. Zero mismatched frames, clips or missed blocks on the successful runs. CRC covers the 768,000 little-endian PCM bytes. The browser does the same C++ work ahead of listening, then loops the verified replay buffer. Solo uses the saved dry observer copy. The 12 ms monitor crossfade during edits stays out of the recording. The input is a scripted band. No physical input or playback was used.

## Why the recorder can fall behind

[Stream](stream.hpp) uses R15 pages, each with 480 frames, sequence, generation and CRC. A page is 2,048 bytes and covers 10 ms. Reads fetch one page, writes batch four. The R138 model cycles through 256 loaded cold reads and 192 save writes in logged order, restarting each trial. Mean service was 3,658.9 µs per read and 24,875.3 µs per four-page write, plus 8,769 µs for sync and close. A shared worker spends about 9.88 ms per 10 ms on those averages alone. Bursts matter.

| Simulated storage | Pages per FIFO / cached per take | Write high | Final drain after wrap | Result |
|---|---:|---:|---:|---|
| One worker, browser | 16 / 8 | 16 | — | Felt aborted at 770 ms. Band restored |
| B and C, browser | 16 / 8 | 7 | 36.251 ms | Both overdubs and undo match |
| One worker, native deep buffer | 32 / 32 | 26 | 152.310 ms | Same three CRCs and undo |

The shared worker serializes reads and writes. The split model allows one reader and one writer on distinct workers. On the turn, cached first pages supply replay until the last write and sync finish. The parent stays immutable until the candidate passes a full verification lap. A failed operation closes the simulated sink, discards pending work and retains the parent. The browser reopens that tape for the monitor. No partial candidate is offered as a saved take. Recovery assumes the old media remain available.

R120 uses 48-frame numbered blocks. The reader stages Main three blocks early and Alpha sends the sum on Send. A repeated earlier packet at 1,217 ms is rejected. Free-running numbering at ±600 ppm would differ by one block at 1,667 ms and by 3,456 frames over 120 seconds. Using the transport as the sole clock with storage service scaled ±600 ppm left the PCM identical. This models packet identity and lead time. There is no physical link or USB scheduling measurement.

| Split rehearsal | First fault or result |
|---|---|
| +50 ms on the four-page write starting at page 160 | 10 slots used, same trio |
| +250 ms on that write | Full at 1,770 ms |
| Flipped sample on page 171 | Invalid at 1,744 ms |
| Sync rejected after the wrap | Failed at 4,036 ms |
| Stop during the take | Interrupted at 1,717 ms |
| Four slots only | Full at 50 ms |

Every failed third pass, including the late packet, was followed by a full replay of **03eae81d**. Each failure row counts the first rejected operation and stops. A later injection never runs in that turn.

## Cost and limits

Arm GCC 12.2.1, Cortex-M33 Thumb softfp, FPv5-SP, size optimization. [Compile-only probe](budget.cpp) reports **201,760 bytes** for the compact deck across the simulated roles or **414,752** deep. These totals include the 78,248-byte band, the reused 228-byte rack within it, queues, three prefixes, link and scratch. The cycle function has a 2,488-byte static stack frame before callees. The fixed rack and score slots become reusable. Static RAM stays reserved. The deep case leaves about 115 KiB of a stock RP2350’s 520 KiB before stack and the rest of firmware. It exceeds RP2040 SRAM.

Three disposable 819,200-byte files live in host memory outside these totals. A future 8 MiB external bank could budget 2,457,600 bytes for them. The tester also keeps five 768,000-byte observer buffers outside the deck. No actual PSRAM, flash image, filesystem, SD latency under simultaneous traffic, firmware fit or hardware deadline is verified.

One optimized native run, microseconds per 1 ms block, 4,000 blocks per phase. Timings include the engine, packet processing, mix and simulated queue work. They exclude the observer, setup, pattern swap and browser. Storage latency runs on virtual time.

| Pass | Live + print mean | Tape alone mean | Saved mean | Live / tape maximum |
|---|---:|---:|---:|---:|
| Rhythm | 2.174 | 1.273 | 0.901 | 17.779 / 16.659 |
| Felt | 3.649 | 1.260 | 2.389 | 20.989 / 19.250 |
| Glass | 3.508 | 1.263 | 2.245 | 27.539 / 17.970 |

Zero host blocks exceeded 1 ms in that run. These savings include retiring the writer. Real simultaneous read and write service, the live link and other firmware loads remain the next measurement.

## Reproduce from labs/sequencer

```sh
make test
make r141
make r141-sanitize
/opt/browser-venv/bin/python tests/sound.py
```

`make r141-trace` runs the native and WebAssembly checks without a browser. Use the Labs clone with the local commits in [pin.py](pin.py), GCC, Emscripten, Node and Python. It takes the stall cases from R15 696b6bee73f3, the chord and voices from R25 243c31b1ff97, drums from 64061fdd9210, the link and drift range from R120 a651c54991da and service traces from R138 ca8c20fbe0be. The hash-checked Afterimage input supplies the R25 tables. All writes are simulations. The optional Arm compiler emits sizing objects only.

[Compact trace](fixtures/report.csv) has 29 matching native and WASM rows and 22 complete turns independently checked in Node. [Deep trace](fixtures/deep.csv) is the native single-worker comparison. Commands 1, 0 and −1 mean print, replay and undo. Fault IDs 0–9 select normal, long stall, brief stall, late packet, corruption, sync failure, stop, faster service, slower service and four slots. Error codes 0–6 mean success, empty reader, full writer, link, invalid page, sync and interrupted. Times are relative to the start of each command. A zero frame count means no accepted output.

Example for the next owner — reset to split, run three `runTurn(1,10000,0)` calls, then `runTurn(-1,10000,0)`. Expect the first four CRCs in the table. Read `samples(0)` only on success. The driver requires assertions. [Checks](check.cjs) show the calling sequence. Machine-specific timing and sizing go to `build/r141/*.log`. The single file is `build/r141/Tape-relay.html`. The lab serves `dist/tape.html` on port 8110. If the service is absent, run `python3 -m http.server 8110 --bind 0.0.0.0 --directory dist`.
