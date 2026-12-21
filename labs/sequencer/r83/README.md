# R83 · NIGHT 8 on YD A

[Inspect the first miss](https://ai.dweomyr.it/minimidi/sequencer/r83.html) · [Play the R47 score](https://ai.dweomyr.it/minimidi/sequencer/night8.html) · [MIDI](results/midi.csv) · [Timing](results/timing.csv) · [Silent release](results/handback.txt)

**The events matched. The first deadline slipped 360 ms into the song.** At frame 17,280, Halo selects program 1 and plays A4, then Pocket selects program 2 and plays F♯2. The bell and hi-hat land together. The original 48-frame build with Soft Keys exceeded 1 ms on that block. It missed 40 of 15,361 full-band windows. The two revised builds missed none.

## Decision for R63

Try **48 frames at 48 kHz, Speed** if the image has room. Allow time for real I/O and keep heavy edits out of the callback. The worst measured window left 159.840 µs. At 32 frames the combined edit overran by 173.493 µs. If space is tighter, Cursor at 64 frames passed both sinks. These are isolated single-core SRAM measurements.

| Soft Keys, all eight cases | Total windows | R47 late | Cursor late | Speed late | Speed peak excluding edits |
|---|---:|---:|---:|---:|---:|
| 32 frames · 666.667 µs | 156,013 | 388 | 1 | 1 | 473.960 µs |
| 48 frames · 1,000 µs | 104,011 | 259 | 1 | 0 | 552.392 µs |
| 64 frames · 1,333.333 µs | 78,008 | 155 | 0 | 0 | 762.768 µs |

| One RP2040 firmware per run | Full band peak, 48 | Edit burst peak, 48 | Events only late, 32 / 48 / 64 | Text + data + BSS | Peak stack |
|---|---:|---:|---:|---:|---:|
| R47 · baseline | 1,530.392 µs | 4,328.856 µs | 261 / 5 / 3 | 224,256 B | 1,900 B |
| Cursor · tuned | 606.648 µs | 1,002.592 µs | 1 / 0 / 0 | 224,320 B | 1,900 B |
| Speed · hot | 455.208 µs | 840.160 µs | 1 / 0 / 0 | 234,564 B | 2,732 B |

- **R47** uses the original sequencer with the [measurement harness](trial.hpp) at `2aeecf3c4053`. A separate four-run pilot preceded the three 48-run sweeps.
- **Cursor** checks chronological order on a dirty pattern, then walks existing links. Reverse, swing, curves, repeats and unordered rows keep the general search. Keep 8 copies validated rows in order. A move shifts only neighbours crossed. The headless API and engine size stay unchanged.
- **Speed** changes only `board.cpp` from `-Os` to `-O3`, including the inline replay, Keep and instrument code. This costs 10,244 bytes against Cursor. The same image contains the sequencer, recorder, cue engine, Soft Keys and both sink choices. Sizes include test inputs and 20,800 bytes of trace space. A guarded 16 KiB stack sits separately. YD A used Cortex-M0+ Thumb (Armv6-M, software float). Both revised RP2350 profiles linked only (Cortex-M33 Armv8-M Mainline, softfp, nominal 150 MHz, 220,812 / 230,188 bytes). All use internal SRAM with no PSRAM, flash payload or SD dependency.

## Replay the evidence offline

From `labs/sequencer` on branch `labs/sequencer`, with the pinned Git objects available locally. Tested with C++20, Node 22, Emscripten 3.1.64, Pico SDK `bddd20f928ce`, Arm GNU 12.2, CMake, Ninja, Python 3 and Playwright Chromium. Set `PICO_SDK_PATH` if outside `/opt/pico-sdk`. No hardware target runs from Make.

```sh
make r83
make test parity r24-trace jump-trace sanitize r24-sanitize r47-sanitize
node r47/replay.mjs firstNote | build/r47/run >build/r83/first-note.jsonl
```

`make r83-trace` rebuilds native, WASM and Arm, then verifies [saved packets](results/) including checksums, sequence numbers and exact interleaving. `make r83` also exercises the interactive report in an offline browser and installs it at `dist/r83.html`. Open `build/r83/R83-Night-8.html` locally. [yd.py](yd.py) is the supervised collection record for the closed R83 assignment. Replaying the saved data does not use it.

| Input | Expected on A, native and WASM |
|---|---|
| `band` · `boot 1`, `play`, `advance 737280`, `keep` | 350 ordered MIDI events. First PC then D–F–A at 11,520. 351 rows with tempo. |
| `play` | Start at 480, first attack at 12,000. The 240 ms rest survives. |
| `firstNote` | D–F–A and a second source's D at 12,000. Four recorded once at tick zero, three monitored. Second D releases 17 frames later. |
| `remote` | Port 1 starts, parks, continues and sets position. Port 0 ignored. |
| `clock` | Loss at 359,040. Halo exits once at 368,640, bar 5. Pulses resume at 373,440 and tempo settles at 100 BPM. |
| `send` | Wait 20,000 frames. Deliver 768 clock callbacks with port mask 5. |
| `rolling` | Keep bars 2–9 unarmed. Opening D and pedal cross the cut, releases at +17 and +54 frames. |
| `keepEight` | Too short at 737,279. At 737,280 copy 353 rows, move ID 4 from 11,520 to 12,000 and undo. Another attack at +3 and Keep at +4. Both successful copies in one service window. |

### Files and units

- `build/r83/lines.json` holds the injected [R47 commands](../r47/README.md). Each case starts fresh. `advance n` services [now, now + n). Apply actions in order before the next frame's score. Each frame is 1/48,000 s. At 125 BPM a bar spans 92,160 frames. A quarter has 2,880,000 ticks. Tempo is in milli-BPM.
- `build/r83/board.json` decodes actual YD replies. [midi.csv](results/midi.csv) has one copy of each case, 2,342 rows in all. Preserve ordinal within each case. Track and source are zero-based, status and bytes decimal, port 0 playback and 4 monitor. [packet.py](packet.py) decodes the complete tagged stream, including command readback, notices, cues, bars, pulses, opening state and take IDs. The input and trace are downloadable from the page.
- [timing.csv](results/timing.csv) gives per-run maxima and miss counts. `firstLate`, `at`, `seqAt` and `regularAt` are zero-based block start frames. Blank first miss means none. Divide `budget`, `worst`, `seq`, `regular`, `copy`, `move` and `load` by 125 for µs. `seq` ends before instrument rendering. `regular` excludes windows with Keep, move or undo. `stack` is bytes. Each peak is independent. The capture records the first late block's position and the worst duration, without a duration for every block.

## Measurement boundary

**On the board.** A verified YD RP2040 ran the compiled command list as fast as possible at 125 MHz. The commands include simulated MIDI, remote controls and pulses. The board generated all sequencer outputs. UART selected a case and read the finished trace. The 24-bit SysTick check gave 624,994–625,002 cycles in 5 ms. The timer covered command application and readback, engine work, trace writes, edits, and optionally dry eight-voice Fixed16 Soft Keys and mono saturation. A terminal command on a boundary gets its own window. The final partial window gets the nominal budget, including the four PCM frames of the edit burst. Load, watchdog service, PCM reduction, final export and transfer are separate. No wall-clock input jitter, flash execution, full Studio I/O or acoustic latency was measured.

**PCM.** Program changes stay in the trace. The single instrument uses note and CC deliveries with distinct source, track and monitor identities. All 148 traces matched the host, including callback order. Rendered packets also matched the mono sample checksum, peak, nonzero count, clips and final voice count. For `band` the checksum was `5be4de8b` with peak 4,819, zero clips and zero final voices. Start at 2166136261, XOR each sample as uint16 then multiply by 16777619 modulo 2³². Native and WASM compared every sample. `build/r83/band.wav` is the native dry print. The board returned checksums, so no complete board PCM stream is claimed.

**Original sound.** [sampler.mjs](sampler.mjs) fed the captured band MIDI through the R46 sampler and Ember on the host. Both channels matched all 737,280 PCM16 samples of `build/r47/night8.wav`. SHA-256 per channel was `104d387fbc025ba55ab19858d317c6deb0e2fc9a0259c2eaac3f149ce7d84625`.

**Pins and handback.** R46 `a26b3941703a`, R47 `3027d79abf03` and R82 `7ce0ac1a04ee` supply the pack, fixtures and lightweight DSP path. The original host trace hash is checked in [evidence.py](evidence.py). The rebuilt RP2040 image hashes matched the [SRAM session log](results/handback.txt). On the reduced rig the live UART heartbeat, identity, A straps, SWD and flash readback checked the powered path. No voltage measurement. Only probed A ran temporary watchdog-protected SRAM code. No flash write, OLED, PIO USB hub, SD or physical audio. At 23:48:35 UTC A was back on the original verified 49,152-byte image `web-A-01604f693d9d`, heartbeat advancing, GP2–22 released and PIO idle. Probe slot 0, bridges off, no pending work, lock released.
