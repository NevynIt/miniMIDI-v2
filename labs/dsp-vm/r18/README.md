# R18 · Change a sound mid-chord

[Open Live Edits](https://ai.dweomyr.it/minimidi/dsp-vm/live-edits.html) · [Studio handoff](HANDOFF.md) · [Raw measurements](results/)

**Listen → Stage both → Activate → Revert.** The instrument gets softer and the filter darker at the gold marker. Use **Run silent** to watch the same render. Play the four examples below the editors to hear the sustained chord cut out on a direct reload.

**Recommendation** — Transfer state when the layouts agree. For a different instrument, let new notes pick it up. Reserve the four-block crossfade for changes that need to affect every sounding voice immediately and have the render budget for two versions.

## What stayed audible

One six-voice Glass Tide rack feeds a mono Velvet insert. Fixed16, 48 kHz, 64 frames per block. The held-note test starts three keys, holds one with the sustain pedal and waits 12,032 frames after the edit before the next note. The separate filter test stops a constant input of 16,000 at the edit.

| Switch | Silent blocks out of 188 | Filter tail above 16 PCM units out of 256 | First dry jump in PCM units | Cost |
|---|---:|---:|---:|---|
| Direct loader | 188 | 0 | 6,193 | Replaces the sounding VM |
| New notes | 0 | 256 | 177 | Old versions live until release or steal |
| Transfer | 0 | 256 | 482 | Copy matching state once |
| Crossfade | 0 | 256 | 177 | Render both versions for 256 frames |
| No change | 0 | 256 | 177 | Reference |

[Digital probes](results/trials.csv) · [First and last samples by boundary](results/boundaries.csv)

**250.67 ms** is the measured hole up to the next attack in this score. It depends on when the player strikes again. It does not measure USB latency. A silent block has 64 exact zeros. A single zero crossing counts toward longestZeroFrames only. A nonzero edge can still click.

The [complete Studio simulator](results/session.csv) also lost all three voices on an effect-only install **and on a rejected effect**. Studio's original install stops the band, runs the loader in a paused window and resets on resume. The invalid packet preserved both IDs but produced silence. With staging, all nine combinations of A, X or both and the three transitions preserved the held sound. A damaged X rejected the entire pair, kept both IDs and released its temporary allocations.

[Rollback](results/rollback.csv) reversed each edit 512 frames later. All nine restored both original IDs with zero silent dry or wet blocks over the next 180 blocks. The tests also cover duplicate C notes, a stolen voice, sustain, early reversal during spill, incompatible layouts, missed cues, damaged and truncated images, incorrect offsets, oversize uploads, loader preflight failures and a second undo. Reinstalling an identical pair by transfer or fade matched the unedited samples exactly.

## One Studio engine

The [committed loader](../../usb-descriptors/studio/loader.hpp) has Git blob `315f0e116a0e631f785cd99e1746ca8d117bb010`. SHA-256 checks [pin the 22 shared inputs](studio.sha256). The first rehearsal used Studio `8919e898757d`. The final integration uses R08 `68a258cb8d291e708386e02ea72895a77140dd26`, which retains that loader and adds the six-cover sequencer. The disposable build combines the normal Studio, Patchbay, sequencer, Lua, MIDI and DSP with the live edit commands. No changes to the USB checkout.

| Gate | Result |
|---|---|
| [R04 in native and WASM](results/wasm.csv) | All 12 stereo PCM hashes agreed over 153,600 frames each. All nine swaps reversed. |
| [Studio desk](results/studio.txt) | Zero mismatches against the isolated renderer over 196,608 stereo frames including rollback. |
| [R08 playing Glass Tide](results/glass.csv) | Two laps plus 0.5 s per policy. The 21 cues and 463 engine events survived activation, rollback and controller detach. Timeline and counters matched every 4,800 frames. |
| [All six unedited R08 covers](results/covers.txt) | Original checksums over 11,761,664 stereo frames. The native trace matched all 1,940 R07 entries. Both engines passed takeover, recall and rejection tests. |
| [Browser](results/browser.txt) | Phone and desktop through the live origin. Real assembly, loading, switching, rejection and PCM, with the audio sink replaced in memory. All 16 gallery destinations passed. |

The browser compiles both editors with the Studio C++ assembler and stages real DVM packets. It models one board and one fixed desk. The two traces show the dry A and wet X render head. Listening schedules buffered playback after a click. Browser scheduling, concurrent USB traffic, acoustic results and physical-board timings are outside these tests.

## Space and time

| Requested C++ payload in bytes | Active | First synth or pair peak | Effect only peak | Repeated pair peak |
|---|---:|---:|---:|---:|
| [Native isolated, 64-bit](results/trials.csv) | 26,832 | 54,912 | 27,888 | — |
| [Editor WASM](results/wasm.csv) | 19,484 | 39,516 | 20,160 | [58,920](results/repeated.csv) |
| [Full Studio WASM](results/session.csv) | 26,709 | 46,741 | 27,385 | [66,145](results/studio-heap.csv) |

Staging adds 20,032 bytes for A or A+X in both WASM builds. X alone adds 676. For repeated edits the active, rollback and candidate versions can coexist. Usage plateaued at the second edit over ten swaps. The audio path made zero counted heap calls in the staged probes. Counters track requested C++ new/delete payload, plus the native host object in the first row. Allocator headers, fragmentation, C allocations, stacks and fixed upload buffers are separate. The editor display reports its own WASM instance.

| Unified ELF | Flash bytes before → after | Static SRAM before → after | Heap span after |
|---|---:|---:|---:|
| RP2040 M0+ | 1,455,140 → 1,472,180 | 183,824 → 184,788 | 69,164 |
| RP2350 Arm M33 | 1,441,864 → 1,457,952 | 179,516 → 180,880 | 335,216 |

[Link maps](results/arm.csv) include a second 2,060-byte packet buffer for paired edits. BSS grew by 2,372 bytes. Changes in linked data placement offset some of that increase. The span from `__end__` to `__StackLimit` precedes dynamic allocations. [Compiler stack reports](results/stack.csv) are per-function frames. Decoder and installer alone total 14,520 bytes on M33. Staging uses Studio's existing 24 KiB control workspace. Live::process uses 240 bytes on M33 and 224 on M0+ before callees. No board watermarks were taken.

- **RP2040** — Prefer X only. Repeated paired edits leave only 3,019 bytes if WASM payloads are used as a rough proxy, before allocator overhead or other runtime demand. Avoid promising this mode on the small board.
- **RP2350** — The same proxy leaves 269,071 bytes. Try state transfer first. Internal SRAM alone is the candidate. The planned 8 MiB PSRAM, SD and DMA contention were neither required nor measured.
- **CPU** — [Host timings](results/times.csv) across five trials put the median paired switch block at 2.48 µs for transfer, 3.13 µs for new notes, 4.68 µs for fade and 28.78 µs for direct load. The unchanged median was 2.28 µs. No host block exceeded 1,333.33 µs. Host timings do not predict Pico deadlines.
- **Crossfade limit** — [Prior RP2040 Studio runs](../../usb-descriptors/STUDIO.md) peaked at 902 µs for Glass Tide with as little as 44 µs spare for Afterglow. [R16](../r16/HANDOFF.md) measured 653 µs for the M33 30-voice chain in a different 666.67 µs slot. Neither result establishes room for a duplicated render. Measure four consecutive transition blocks under load before allowing a fade on a full desk.

## Reproduce offline

From `labs/dsp-vm` with the lab toolchain and the local R08, R07 and legacy Studio Git objects available. The measurements used GCC 12.2, Emscripten 3.1.64, Node 22.24, ARM GCC 12.2.1 and Pico SDK 2.1.1.

```sh
bash r18/check.sh
bash r18/integration.sh
bash tools/web.sh
node r18/browser.cjs http://localhost:8101/
node tests/demos.cjs http://localhost:8101/
```

Use the container IP for an origin bound there. The first script checks optimized C++, ASan/UBSan and browser-engine parity. The second extracts the pinned Studio into `build-r18/full`, links both baseline and edited ELFs and tests the actual Studio command handler and six covers. Neither script flashes hardware. Outputs go to `build-r18/results`. Timing varies with host load. [The command handoff](HANDOFF.md) documents the fixed rehearsal profile, RAM lifetime and boundaries.
