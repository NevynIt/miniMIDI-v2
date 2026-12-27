# R211 · FW-HAL-PIXEL v1

[Inspect Pixel output on Labs](https://ai.dweomyr.it/minimidi/apc-emulator/pixels/) · [Header](pixel.h) · [Minimal caller](example.c) · [Evidence](evidence.txt)

Can one memory view drive four different simulated displays without knowing musical state? Yes. All 36 source and destination encoding pairs passed on PC. Four reference sinks reproduced exact bytes in native C and WebAssembly. This is a HAL memory and service contract, not a physical driver.

## Import

From labs/apc-emulator/r211 or the staged handoff, take **pixel.h and pixel.c**. Compile as C11, link from C or C++17. No fixture or MIDI dependencies in the provider. The producing commit is in the staged REVISION file. MIT, NevynIt, see fixture/LICENSE.

```sh
gcc -std=c11 -Os pixel.c example.c -o /tmp/example211 && /tmp/example211
bash check.sh
```

The check needs Bash, GCC/G++, Python 3, Node, Arm GNU and /opt/emsdk/upstream/bin/clang. It verifies the pinned inputs, runs the native reference and sanitizer tests, compares independent golden bytes and CSV, runs WASM parity and reports object sizes, undefined helpers, stack and hashes. For the visual test serve the staged web/pixels folder under a local HTTP root, or use the existing hosted server. Run `node browser.cjs http://127.0.0.1:8103/pixels/` with Playwright. From the checkout, bash publish.sh refreshes the static assets. Hosted origin checked by byte comparison and muted Chromium. External proxy returned its sign-in redirect.

Try Reset, Step, Queue copy twice, then Try bad stride. Active #1 and pending #3 survive. Finish twice. Change the LED limit or select the LCD for the R162 capture. Each Step uses at most 256 pixels. Finish runs multiple such turns for inspection. The bytes are from WASM memory, not browser-generated artwork. The fixture has no sound or physical APIs.

## Contract

- Supply a real, accessible buffer of the declared byte extent, stable for the lease. Geometry starts at the top left. Positive width and height are uint16. A strip is N×1, including a single RGB lamp. A matrix can reverse odd rows by setting snake=1. The input and destination formats can differ. The destination kind restricts formats to MONO or PAGE for OLED, 565BE/LE for LCD, RGB/GRB for strip and matrix.
- Byte stride includes padding. MONO packs rows left to right with bit 7 first. PAGE packs eight vertical pixels in each column byte with bit 0 at top. Its stride advances one page. Final padding need not exist. Writes preserve unused bits and row gaps. Bright pixels satisfy 77R + 150G + 29B ≥ 32768. RGB565 truncates 8-bit components and expands by floor(component × 255 / maximum), matching R162. LED outputs apply floor(component × limit / 255). This is a brightness scale, not electrical protection.
- Use px_get and px_put for checked logical 0xRRGGBB access. Initialize a separate px_sink per target. Serialize all access on one owner, with no overlapping writable buffers or aliased control objects. Do not edit the sink fields directly. Descriptors are copied, not the pixels. The caller guarantees immutable source storage until release. No callback or runner pointer is retained. The source rectangle fits at destination x,y or submission fails before mutation. No automatic clipping, scaling or in-place conversion.
- Give each request a fresh nonzero ID. At most one active and one pending job. A successful replacement releases the old pending lease immediately, updates replaced and increments skipped. Inspect after each submit. Use this policy only for superseding frames. For distinct dirty tiles wait for the pending slot before sending another. Invalid submissions leave both slots intact. px_service(s,1..256) starts a waiting frame if idle, processes at most the requested pixels of one job, then returns PX_MORE, PX_DONE with last_id updated, or PX_IDLE. Completion releases that source. Counters wrap modulo 2³². px_cancel releases both leases, leaving partial output and counters intact. Repaint after cancellation. Reinitialize only when quiescent.
- Consumers R216/R221/R222/R259/R282 can import the same pair. R235 must separately verify wiring, pin ownership, bus deadlines and completion. Neither R157 APC lamp traffic nor key mapping goes into pixel.c. Simulated completion means RAM written, not visible hardware. No concurrent producer safety, DMA, GPIO, USB, PIO or SPI is provided.

## Acceptance and resources

Plan 603a5a2, architecture 3a51b72, inventory 06. R204 1ce55d19b1374744b0a157f0f4a245b5cda60c47 supplies fixture/include and runner.c unchanged. R162 06f5df3cfdfa092f1ab5790158b694cf2ecd76b1 supplies evidence/start.png. decode.py reverses its preview and checks the published SHA-256 of the original 115200 RAM bytes. R157 1cb16dff6f657c0baf29f5afb62c7a39b96ff009 performance/controls.hpp panelPacket(0,0x9005) supplies the example 19 90 20 05. The USB header is outside the R204 channel record. PB is a MIDI observation double and CALL is identity. RR alone services the actual pixel sink. No musical renderer, lamp driver or audio workload is duplicated.

The test driver gives R204 a single 32-frame window per turn at 48000 Hz, one event in the first window only. One PB, CALL and RR per window, zero voices. The service itself has no audio-clock dependency. The trace starts a seven-pixel transfer, queues #2, refuses #3 and replaces #2 with #4. Complete both with 256-pixel turns. golden.csv columns are fixture index, byte count, next audio frame, last ID, skipped count, replaced ID, final result, delivered count, separate MIDI hex. golden.py compares each native target byte to an independent oracle and reports the first mismatch. parity.cjs compares WASM after both completions. Failure and recovery include invalid formats, overflow, undersized storage, aliasing, duplicate IDs, out-of-bounds tiles, cancellation, padded partial pages and independent differently ordered sinks. Tests exhaust all 65536 RGB565 values.

| GCC -Os freestanding | Text bytes | Data / BSS | Own service stack | Service + largest local path |
|---|---:|---:|---:|---:|
| x86-64 | 2018 | 0 / 0 | 80 | 112 |
| Cortex-M0+ Thumb soft float | 1196 | 0 / 0 | 48 | 96 |
| Cortex-M33 Thumb soft float | 1162 | 0 / 0 | 56 | 88 |

Local path sums use service + write_rgb + address, excluding runtime helpers and caller. Compiler reports and object SHA-256 in evidence.txt. No heap. Arm caller owns 100 bytes per sink including both descriptors, plus target and leased sources. A tile source suffices. Simulated output storage including final padding is 1040/75/208/115200 bytes. Demo-only buffers and R204 rows are separate. One service call does at most 256 pixel reads and writes plus constant descriptor handling. No PB entry in the provider. Unlinked Arm objects require memset and M0+ arithmetic and switch helpers. No transitive SRAM closure, measured cycles, emulator counts, CPU clock, IRQ margin, bus rate or WCET established. Strict deployment unqualified. Shared feedback and recovery checks are limited to output separation and lease handling. No target releases changed.
