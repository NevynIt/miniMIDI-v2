# R86 · Swap Atlas surfaces under a held note

[Try Atlas](/minimidi/lua-runtime/r86.html) · [Rescue trace](results/trace.csv) · [MIDI input](results/midi.csv) · [Host runs](results/runs.csv) · [Arm estimates](results/arm.json)

**Recommendation for R32** — Bind the two pages once, then close Lua. A swap only needs a picker and the applied values. Offer a private live function for a knob when someone wants a custom response. Load it in advance, reuse its tables and close it explicitly. Keeping an idle interpreter open costs as much steady memory as the non-allocating callback.

## Try it

1. Hold B4 and choose Space. Tap the sixth pad for Blend 80. Switch to Voice and use the peer control to change Blend to 32. Returning to Space lights the third pad. No key change occurred.
2. Enable Lua on Voice, then press **Runaway test**. Space times out. The attempted turn leaves the applied value alone. The very next turn works natively and Voice still owns its state. Release B4.
3. Press **Run rescue** for the reproducible 12-step version, including a second failure under sustain. **Replay 3,600 blocks** checks a complete performance against the native sample checksum. Choose **Enable sound** to hear the same samples as the scope. The guide plays one 200 ms slice per step. The full replay runs continuously. Browser timing is excluded from the measurements.

## One firmware path

[Atlas](../examples/atlas.lua) still sets up the 1,024-sample reed, a 32-step pattern at 100 BPM and Echo. Its job exits. [Surface](surface.hpp) and the existing three consoles share a single station, settings, allocator and stack lease. Build with `MM_R86`, `MM_R69`, `MM_DSP` and `MM_LUA` enabled. The native mixer feeds the DSP-VM Fixed16 Echo. The surface never advances a second sequencer clock.

- Construct one surface per station after boot. Destroy it before the station. Deliver inputs in time order on the control owner, then call `refresh()` after any console edits and read `feedback()`. The standalone replay applies control changes before each 64-frame render. The combined firmware should pass accepted values at a block boundary and keep Lua loading and callbacks off the audio interrupt.
- A [Voice](voice.lua) or [Space](space.lua) table supplies `main`, `motion`, eight `pads` and `turn(value, delta)`. The first three fields become native bindings. A live turn returns one integer for its motion parameter, saturated to 0–127. Closing Lua keeps the mapping and restores the native step curve. The page has no shell globals, I/O, shared instrument pointers, timer or polling job.
- The control job borrows two distinct lease bits outside the six shell and background slots. Each page has at most 2,048 source bytes and a 16 KiB allocator limit. Lua count hooks allow 2,048 instructions for setup execution and 512 per callback. These are VM instruction limits. Parsing, allocation, collection and teardown also take real time.
- A rejected replacement keeps its last native mapping. A [runaway](runaway.lua), bad result or allocation failure discards that turn and closes only the affected job. Re-enabling is explicit. Feedback comes from quantized instrument values. A value between presets lights no pad. Revision counts changes of the three displayed values.
- The panel, `:panic` and `mm.panic()` use the shared station emergency path. MIDI CC120/123 also resets surface keys and sustain. Panic silences voices, pattern and echo. Resume restores the pattern from its beginning. Pattern note-offs and keyboard note-offs now have separate ownership even at the same pitch.

| Input | Meaning |
|---|---|
| Cable 0, notes, CC64 | Keybed and sustain always handled natively |
| Cable 0, CC1 / CC74 | Peer Blend / Feedback edit |
| Cable 1, Shift 98 + Select 86 | Open the R68 chooser, then release pad 24 for Voice or 25 for Space |
| Cable 1, pads 0–7 / CC48 | Active main parameter presets / relative K1 |
| Cable 1, CC49 | Relative K2, mapped directly unless callbacks are enabled |
| Cable 1, Shift + Stop 81 / Play 91 | Panic / resume |

Relative deltas are 1–3 and 127–125 for the negative direction. Voice maps Gain and Blend, Space maps Blend and Feedback. Both drop knob turns while choosing. The [MIDI file](results/midi.csv) uses absolute frames at 48 kHz, decimal status bytes and stable row order for ties. R68 uses the same two synthetic inputs. [The independent reader](parity.cjs) also plays its “B / Shift first / 0 ms / trigger up first” case, substituting Space 25 for Patterns 35.

## Failure and recovery

[The walk](walk.hpp) applies each action at the listed frame and renders 150 blocks. Lamps in the trace are zero-based, with −1 for none. The web page labels pads from one.

| Frame | Check |
|---:|---|
| 28,800 | Space shows the peer’s Blend 32, lamp 2, B4 still down |
| 38,400 | Live K2 moves Feedback to 63 at revision 3 |
| 48,000 | Space loops, times out and closes. Feedback stays 63 at revision 3 |
| 57,600 | Direct K2 reaches 64. B4 releases with zero keybed notes left |
| 67,200 | Voice callback reaches Blend 33 |
| 86,400 | Another timeout under sustain, then Panic. Zero voices and 150 of 150 blocks exactly silent |
| 96,000 | Resume and reinstall Space. Feedback reaches 63 |
| 105,600 | Both jobs closed. All 150 following blocks contain signal |

[The tests](replay.cpp) also preserve a peer console variable, check a same-pitch D3 release in both directions, force 128 allocation failure thresholds and exercise 100 teardown cycles. Syntax errors, invalid mappings, memory exhaustion, setup loops, forbidden console access and non-integer results all leave a usable direct route.

## Paced host results

Each [pass](replay.hpp) uses one saved 2,753 B Atlas configuration. All 15 mono PCM16 streams were byte-identical across 230,400 samples each. Every pass made 1,428 applied changes, 12 switches and 72 paired key presses and releases. Of 1,884 MIDI messages, 1,200 were K2 requests. The chooser consumed 156, leaving 1,044 K2 edits. Native and WebAssembly both produced checksum `739dbc3c` over sample words. The file digest is in [summary.json](results/summary.json).

Times in µs, three passes and 10,800 blocks per row. K2 includes MIDI dispatch, the optional callback, application and readback. The last column is peak requested Lua heap during playback in bytes.

| Mode | K2 median | K2 p99 | Worst block | Jitter p99 | Misses | GC steps / longest pause | Peak heap |
|---|---:|---:|---:|---:|---:|---:|---:|
| Lua compiled out | 5.13 | 6.79 | 46.10 | 632.93 | 1 | 0 / 0 | 0 |
| Bind and close | 4.81 | 6.58 | 119.41 | 647.17 | 4 | 0 / 0 | 0 |
| Parked, callbacks off | 5.17 | 6.55 | 68.77 | 662.20 | 2 | 0 / 0 | 15,390 |
| Live, reuse table | 13.37 | 15.89 | 63.47 | 652.66 | 1 | 0 / 0 | 15,390 |
| Live, build new table | 18.61 | 37.34 | 89.09 | 685.13 | 7 | 54 / 20.86 | 23,360 |

**15 of 54,000 deadlines missed.** [Fourteen blocks](results/misses.csv) began past deadline. Parked pass 2, block 2,066 began with 2.921 µs left and needed 7.250 µs with no MIDI. No block spent its entire 1,333.33 µs processing budget. No miss coincided with a measured GC step. Host scheduling varied widely. The small differences between native modes and the miss rankings do not establish an advantage.

- Linux x86-64, Ryzen AI MAX+ 395, CPU 10, GCC 12.2.0 Release. [The timer](measure.cpp) rotates mode order across passes and uses absolute steady-clock deadlines at 750 Hz. Work includes control handling, DSP, PCM conversion, checksum and copying. The measured path uses RAM only. Logs and PCM files are written afterwards.
- [Analysis](analyze.py) defines jitter as the absolute change in start lateness between adjacent blocks in a pass. A miss means completion past the next deadline. Worst elapsed times include preemption. The host linker wraps actual automatic Lua collection steps and full collections during playback. No full collections occurred. Fields ending in `_ns` are nanoseconds. Other time fields in the aggregate and run tables are µs.
- Atlas boot requested up to 42,780 B of Lua heap and returned to zero. Binding and closing one page at a time peaked at 7,797 B. Keeping two states added 432 B of job records to the heap shown above. The host surface occupies 224 B and the station 4,016 B, excluding referenced buffers. All modes ended with zero Lua allocations after teardown.

[The independent fault drill](results/rescue.csv) ran **256 unpaced failures** with six held notes. The timeout and close cost 2.40 µs median, 3.92 µs maximum. The worst fault plus render took 13.48 µs. A switch peaked at 0.34 µs, loading the faulty page at 12.99 µs and reinstalling Space at 12.46 µs. On 128 trials the next turn applied natively and six ordinary note-offs succeeded. On 128 trials Panic cleared sustain and the next block was silent. Every reinstall accepted a live turn. This warm loop has different scheduling and instrumentation from the paced runs.

## Board estimates

[Freestanding Arm exercise](arm/main.cpp), GCC 12.2.1 `-O3`, Unicorn 2.1.4. These counts are executed Thumb instructions between markers, including call overhead. The direct and warm turns use the same +1 gesture. Render covers the second 64-frame Atlas block with six additional held notes. The emergency path also reaches the R69 recording owner.

| Core | Direct K2 | Warm Lua K2 | Six-edge swap | Open both | Timeout + close | Panic | Render |
|---|---:|---:|---:|---:|---:|---:|---:|
| RP2350 M33, softfp, FP + DSP | 1,216 | 2,095 | 464 | 186,333 | 34,781 | 32,935 | 101,022 |
| RP2040 M0+, soft float | 3,536 | 4,820 | 566 | 264,643 | 49,626 | 54,457 | 244,968 |

At a nominal 150 MHz the M33 has 200,000 cycles per block. Opening both pages while rendering would exceed that even at one instruction per cycle. Keep setup off the audio path. The M0+ render alone exceeds the 166,667-cycle budget at 125 MHz under the same optimistic assumption. Use reduced polyphony or keep the YD on control duties. The emulator does not model timing, interrupts, contention, USB, flash wait states or PSRAM. Neither board has a measured deadline result here.

The stock internal-memory path uses no PSRAM or SD. Both builds exercise the same conservative 248 KiB linker region. The core links 93,144 B of BSS and 2,728 B of initialized data. Text is 599,280 B on M33 and 638,956 B on M0+. These are experimental links including the harness and R69 owner, without USB or board drivers.

The station occupies 3,720 B and the surface 184 B. Atlas boot peaked at 37,578 B of Lua heap. Direct setup peaked at 5,717 B then released all Lua allocations. Two live pages took 11,062 B of Lua heap + 288 B of jobs + one 24,576 B leased stack. Space timing out left 5,529 B of heap for Voice. Closing the last job released all **35,926 B** to the allocator. A shell already holding the stack shares that lease. The allocator retained its 80,256 B high-water mark after close. The observed stack watermark was 2,436 B on M33 and 2,500 B on M0+. These observations do not cover arbitrary shell recursion.

## Reproduce

From `labs/lua-runtime` on the lab branch, use the existing vendored Lua 5.4.8 and DSP sources, Ninja, CMake, Node, Emscripten 3.1.64, Arm GCC and Python. The emulator uses Unicorn 2.1.4 from the Python path or `build/emu`. A compiler change can change the exact Arm counts. Inspect the generated comparison before updating the reference.

```sh
make r86
make r86-bench
python3 -m http.server 8108 --bind 0.0.0.0 --directory dist
# In another terminal, with Playwright and Chromium available
/opt/browser-venv/bin/python r86/browser.py http://127.0.0.1:8108/
```

Use the existing server when running. The first target checks native and Wasm traces, the independent MIDI reader, the failure drill and both CPU exercises, then builds the lab page. The second runs the paced comparison and writes local results under `build-r86/`. Set `R86_CPU` to an available CPU if needed. The site uses the reviewed tables in `r86/results/`. The measurements run in memory. The page waits for a user gesture before playing and needs no input devices.

Prior results checked locally include [R07](../r07/README.md) at `be022f0b0d8e`, [R43](../r43/README.md) at `0bf8326e4251` and [R69](../r69/README.md) at `9cd57c266eff`. [Preparation](prepare.sh) reads R68 picker and gestures from APC `baf530e65e5c` and reuses the R69 preparation for Sequencer R47 `3027d79abf03`. The console rehearsal matches all ten R47 settings checkpoints. R43 verification here reads its saved transcript.
