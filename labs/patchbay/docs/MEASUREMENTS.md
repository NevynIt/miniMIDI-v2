# Patchbay · PC rehearsal

**17 December 2026.** The 48-frame plan is a useful PC default. Keep the 64-frame option for comparison. Measure both on each board before choosing a firmware deadline. The PC runs below measure CPU work. Listening latency also includes device, browser and scheduling delays.

## Independent checks

| Test | Result in this checkout |
| --- | --- |
| [Native scores](../tests/score.cpp) | Stable MIDI order at 1, 8, 24, 48 and 64 frames. The release and attack at frame 24 remain separate. Cable pulls deliver 6/1/5 messages in the three roles. |
| [Signal rehearsal](../tests/rehearsal.cpp) | Correct ¼ click, room and combined echo across a block seam. A 1½ sum reaches the half-gain insert and returns ¾. Each output of the kit matches a single instance. All 3,000 random multi-cable edits matched an independent 8×8 mix. |
| [Native and WASM render](../tests/parity.cjs) | All 27 logged events matched in the one-second performance. Maximum absolute error 5.96 × 10⁻⁸, RMS error 2.16 × 10⁻⁹ across 288,000 samples at six sinks. The two unused USB sinks were silent. The separate seven-event trace matched exactly. |
| [Browser rehearsal](../tests/browser.cjs) | Chromium worklet with null audio output. Checked the actual signal, dry and processed takes, edits and cancellations, feedback, device absence, group slots, download and reload, WAV export and offline playback. Layout widths from 320 to 1,440 px. |
| Memory safety | Native suites and the reference render passed AddressSanitizer and UndefinedBehaviorSanitizer. Both suites passed again compiled to WASM. |

The browser monitor clamps only at playback and WAV conversion. Neither the matrix nor an intermediate sum clips automatically. An isolated 64-sample sum with a half-gain insert compared float32 to signed Q15 with a wider sum. Against a double reference the maximum absolute errors were 5.42 × 10⁻⁸ and 4.41 × 10⁻⁵. Median kernel times were 0.03 and 0.04 µs on this host, close to the clock overhead. Float32 keeps the PC reference simple. Fixed-point costs on RP2040 remain an open measurement.

## Routing cost

[Benchmark](../tests/bench.cpp), GCC 12.2 Release, Linux x86-64 on an AMD Ryzen AI Max+ 395. Each 12,000-tick run splits a scaled mono signal to two sinks, adds a second signal at one sink and applies half gain there. A simultaneous MIDI source transposes once and feeds wet and dry destinations. Direct and routed processors received identical input. Zero event errors, zero sample differences and no measured deadline misses across 36,000 ticks. Three snapshots and five merges per tick. The benchmark excludes voices, real transports and the UI.

| Frames / events per tick | Direct median | Routed median | Routed p99 | Routed worst | Idle median | Worst edit |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 48 / 1 | 0.06 µs | 0.22 µs | 0.44 µs | 4.71 µs | 0.18 µs | 1.48 µs |
| 48 / 32 | 0.29 µs | 0.54 µs | 1.61 µs | 7.20 µs | 0.12 µs | 2.18 µs |
| 64 / 32 | 0.30 µs | 0.54 µs | 1.62 µs | 4.53 µs | 0.13 µs | 2.14 µs |

For 48 frames and 32 messages the collection median was 0.36 µs, running the plan took 0.18 µs and reading back the sinks took 0.13 µs. Routed time includes collection and running. Readback is a checksum pass. Each configuration also ran 2,400 isolated edits and idle ticks. Maximum edit times describe these small plans. They are no bound on a dense rig. The direct path was cheaper. The reusable plan earns its cost by supporting live wiring with the same callbacks.

A 48-frame window at 48 kHz spans 1 ms. The 64-frame reference spans 1⅓ ms. Applications supply the clock and offsets. A forward path retains each offset within that window. A Return adds exactly one window. Changing from a longer to a shorter tick can truncate delayed audio and clamp delayed event offsets. The clamp counter records the latter. These measurements do not establish end-to-end physical latency.

## Limits and failure behaviour

- The engine allocates fixed storage for 28 nodes, 44 ports, 96 cables, four inserts per port and 12 histories shared by Returns and automatic delays. Each port holds up to 64 float samples or 32 short MIDI messages. No heap allocation occurs in the router. A raw tap is a snapshot before processing. The browser allows one tap choice per pair.
- The router accepts decoded short messages. An event keeps its status, two data bytes, origin, USB cable and local offset. Ties follow cable order and then the original stream order. The sender supplies a generation for stale device rejection. SysEx assembly, device identification and remote transport timing belong to adapters.
- An edit compiles an alternate plan and becomes active at the next tick. Validation failures retain the previous request. Existing forward connections have priority when detecting cycles. Removing a redundant automatic delay also removes its buffered contents. Returns use dedicated memory. The owner serializes render and control operations. There is no thread safety guarantee for arbitrary concurrent writers.
- A full event block drops subsequent arrivals and counts them. A doubling feedback path dropped 1,408 events in the stress run. The separate path delivered all 48 releases. Cutting the loop and invoking Panic each stopped it by the next tick. A shared, saturated destination can lose releases. The engine does no note repair.
- An isolated doubling audio loop reached 16,384 after 16 ticks. A cable cut or Panic gave zero on the following tick. An unbounded loop can overflow float32. Never infer physical output safety from the test. The browser substitutes zero for non-finite final samples.
- Panic flushes the router and calls a rig-level silence hook synchronously. A simulated unresponsive external receiver counted one request. In-process recovery succeeded without a reply. There is no evidence about actual external silence or hardware emergency timing.
- The demo uses a 16 MiB WASM memory per instance. The editor, playback and optional draft or WAV renderer have separate state. The recorder holds 4,096 incoming events. Diagnostic history retains 512 engine entries at a time and 2,048 in the browser. At extreme rates this display can miss traffic. A recording captures only the events at its input. Saving a patch does not save the take.

## Night Ferry

The [native tour](../tests/ferry.cpp) and [offline browser edition](../tests/ferry-browser.cjs) produced identical 16-bit samples for 12,000 blocks, or 768,000 stereo frames at 48 kHz. Zero clipped samples. The four scenes each last four seconds. The MP3 is a listening copy of the PC render.

| Scene | Peak absolute sample | RMS left / right | RMS of left minus right |
| --- | ---: | ---: | ---: |
| Departure | 13,804 | 1,735 / 1,714 | 737 |
| Crossing | 14,485 | 1,771 / 1,744 | 709 |
| Fog bank | 5,733 | 969 / 978 | 563 |
| Round trip | 14,419 | 1,855 / 1,745 | 557 |

With `PATCHBAY_FIXED16` the engine carries Q1.15 samples in signed 32-bit sums. A sink saw 40,932 from two sources. Its half-gain effect returned 20,466. The test also checks saturation at the limits of the wider accumulator. Only the demo’s instruments, delay storage and physical PCM conversion enforce 16-bit sample range. User wiring can clip the result.

The native test connected all 57 cables, verified one delayed feedback path, changed wiring during Panic, checked MIDI output and measured a 375 ms echo. The loop cable adds a further 64 frames to each pass through that route. Changing Echo level leaves the routing plan intact. The browser test observed the live output in Chromium with both AudioWorklet and the fallback. Panic and an unpatched input file each gave silence.

## Board build checks

The [firmware](../pico/player.cpp) uses one core for USB and the other for the 64-frame render. The earlier storage change from separate event and sample arrays to a typed union saved 19,200 bytes. The original float engine is 55,040 bytes on this PC and 45,272 on WASM. The complete Fixed16 `Rig` including echo history is 91,448 bytes on this PC and 78,864 bytes in each Arm ELF. The figures below include the rig, USB rings and an 8 KiB audio stack in BSS. Peak stack usage is unmeasured.

| Offline file | Verified UF2 family | ELF text | ELF BSS |
| --- | --- | ---: | ---: |
| [Pico](../artifacts/patchbay-pico-rp2040.uf2) | rp2040 | 110,736 B | 113,072 B |
| [Pico 2](../artifacts/patchbay-pico2-rp2350.uf2) | rp2350-arm-s | 106,100 B | 112,424 B |

The [build script](../tools/pico.sh) checks each file with `picotool info -a`, [validates UF2 blocks](../tools/check-uf2.py) and finds the exact packed FAT12 disk in each image. SDK revision `bddd20f928ce76142793bef434d4f75f4af6e433`. The [page test](../tests/ferry-page.cjs) used the extracted START.HTM and a virtual serial port into the native C++ player. It exercised serial identification, split replies, rapid edits, release, rejection, disconnect and reconnect. Monitor selection used simulated devices.

**No physical board tests.** On each board, verify enumeration, serial control alongside full-duplex audio and MIDI, sustained 1⅓ ms block timing and Panic under load. The page shows worst render time, late blocks, errors and buffer gaps. USB and host buffers can hold sound already transmitted. An external receiver may ignore All Sound Off.
