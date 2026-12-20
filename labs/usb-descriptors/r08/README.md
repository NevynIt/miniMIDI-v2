# R08 · Six covers, one sequencer

[Open the offline Studio file](../artifacts/miniMIDI-Studio.html) · [Pico](../artifacts/miniMIDI-studio-pico.uf2) · [Pico 2](../artifacts/miniMIDI-studio-pico2.uf2) · [Player guide](../STUDIO.md)

**Offline result, 20 December 2026.** All six performances produce stereo PCM in memory. All six survived controller detachment, manual takeover, editing, saving, switching sets and reopening. The browser test repeated the edits and file round trip on the extracted drive and the standalone page with a silent sink. No physical access, listening, device capture or publishing.

```text
Cover or Run setup → validate Lua → close Lua → install rack, routes and score
                                                         ↓
                                          one 48 kHz sequencer clock
                                            ↙                      ↘
                                notes → Patchbay           cues → controls
                                            ↘                      ↙
                                               Fixed16 stereo mix
```

**Try Tide.** Change the first root from 50 to 54 and put `p.tempo(133)` just above `p.start()`. Run setup. Track 5 starts on 66. Choose **Take over** to hold the current sound while the notes continue. **Follow cues** rejoins at the next event. Saving closes a take and stops playback. A playing snapshot starts from the top on recall.

## What plays

| Cover | Editable score | Actions on the same clock |
| --- | --- | --- |
| First Light | Eight-track band, 112 BPM | One Sweep changes A colour, Echo X feedback and pan. CC12 controls feedback during takeover. |
| Glass Tide | Eight bars of roots and accents on T1, 117.188 BPM | Harmony receives major/minor changes including changes on a held chord. The six-voice A rack replaces A+B. A keyboard attack takes over. |
| Night Train | 16-bar arrangement, 112 BPM | Books A, B, Fill and two track subsets for the next bar. |
| Night Ferry | Call, reply, bass and kit on T1–4, 120 BPM | Four two-bar scenes. A grouped edit changes the cables, desk and X effect at frames 0, 192000, 384000 and 576000. |
| Tide | Lua roots become T5 melody and T6 bass, 98 BPM | Program changes, scene requests and brightness. The long tracks continue over drum scenes. |
| Afterglow | R07’s 69 original rows plus 16 Harmony rows on T8, 109 BPM | Scenes, minor, brightness and a triangle feeding Velvet and delay. The original four DVM images run here. |

## Measured in memory

Each timed run covers two laps plus another half second, without a controller. Native C++ and the actual WASM module agreed on the indicated FNV-1a checksums over interleaved 16-bit samples, nonzero counts on each channel, status, edited score and MMS1 bytes. Both recorded zero engine faults, drops, sequencer overflow or routing errors. The last column is Lua allocator peak in bytes. Every setup closed with zero live bytes. These are host observations.

| Set | Frames | Cues | Stereo checksum | Rows | Edited MMS1 bytes | Native / WASM peak |
| --- | ---: | ---: | --- | ---: | ---: | ---: |
| First Light | 1,669,696 | 130 | `be456c0f` | 125 | 4,132 | 8,404 / 6,200 |
| Glass Tide | 1,596,800 | 21 | `4d093f11` | 40 | 2,351 | 8,409 / 6,205 |
| Night Train | 3,315,392 | 18 | `2e8ee98d` | 125 | 4,137 | 8,409 / 6,205 |
| Night Ferry | 1,560,000 | 18 | `21f599cf` | 163 | 4,933 | 8,407 / 6,203 |
| Tide | 1,904,768 | 181 | `ad229a13` | 141 | 4,508 | 8,411 / 6,207 |
| Afterglow | 1,715,008 | 375 | `e3675944` | 85 | 7,998 | 8,448 / 6,236 |

The [comparison](check.py) also checks 1,940 ordered MIDI and control entries against R07's `expected.csv` at 48 kHz. A separate trace at the actual Synth B input verifies 194 messages. Two laps give 32 balanced triads. After the last complete 48-frame window before frame 1,691,010, a fresh console invocation runs `eval mm.project.wire("keys2", "direct")`. T8 changes from Harmony to B, and the next D is a single 50, released at frame 1,737,248. Cue frames are sequencer positions. Simultaneous DSP attacks can span multiple 64-frame render blocks.

Eight bad setups, including an unknown program, infinite loop and allocation overflow, left playback intact. The test also checks an editor key release on detach, abandoned upload rejection, virtual boot recall and the old Afterglow MMS1 with either legacy script flag combination. Chromium ran each cover's edited setup at 131–136 BPM and reopened its downloaded file with the same source and tempo.

## Fit and boundaries

| Cross-build | Flash binary | Spare before boot banks¹ | Linked heap span² |
| --- | ---: | ---: | ---: |
| RP2040 Cortex-M0+, 264 KiB SRAM | 1,455,140 B | 576,256 B | 70,128 B |
| RP2350 Cortex-M33, 520 KiB SRAM | 1,441,864 B | 589,568 B | 336,580 B |

1. [UF2 inspection](footprint.py) compares the application pages with the ARM binaries. Spare space uses the 256-byte padded payload and 0x1f0000 boundary on a 2 MiB device. The top 64 KiB remains reserved. The drive is identical on both builds, 3,840 FAT12 sectors with 15 files. The six sorted cue indexes occupy 61,632 bytes in flash.
2. The span from `__end__` to `__StackLimit` is before dynamic allocations. It is not a runtime free-memory reading. No PSRAM or SD is required by these projects. The planned 8 MiB PSRAM configuration is untested.

The tested combinations are the five dual racks with two A voices, three B voices and kit, plus the single six-voice Glass rack. Only Afterglow installs all four user images together. One cover runs at a time. Arbitrary patch combinations, USB load, stack peaks, cold boot, real-time margins and physical disconnect remain unmeasured on both boards.

**Board and simulation.** The same session, sequencer, route graph, Fixed16 DSP and MIDI batch limit compile for both. The powered board advances in 1 ms windows with a maximum catch-up of 20 windows per service call. Serial loss releases editor notes and drops partial transfers. USB unmount also releases MIDI keys. A running score keeps its clock while powered. The native harness runs the simulator adapter and models losing the controller while render requests continue. Ending the browser simulation destroys the worker. Pulling the only power cable powers a Pico off.

## Handoff and reproduction

Use the lab toolchain from `labs/usb-descriptors`. The two browser commands use the Playwright Python environment. No hardware commands are needed.

```sh
bash r08/check.sh
make studio
python3 r08/footprint.py
python3 tests/read_ensemble.py --studio
python3 tests/studio_sim.py build/studio-site/START.HTM
python3 tests/studio_sim.py artifacts/miniMIDI-Studio.html
```

[Setup](../studio/setup.hpp) accepts the prepared combinations in its catalog. [Arrangement data](../studio/parts/arrangement.hpp) supplies the five converted scores and R07's cue bindings. [Preparation](../studio/setup/prepare.py) validates DVM sizes and hashes and compacts only the three used slots in the eight-slot R07 file. To regenerate AFTER.MMS after a source edit run `python3 studio/setup/prepare.py` before building. The comparison needs the pinned commits in this clone.

| Source handoff | Revision | Integration |
| --- | --- | --- |
| labs/sequencer R04 | `b7df872a2384` | Cue track and playback, compact Studio limits, constant initialization |
| labs/dsp-vm R05 | `b7aeb688baa3` | Sweep fan-out and rounding. Ordered points with Q7 feedback and MIDI-range colour and pan |
| labs/patchbay R06 | `abd3ff60a6b2` | Grouped publication, one desk snapshot and one MIDI graph revision on next use. Wiring alone emits no notes |
| labs/lua-runtime R07 | `be022f0b0d8e` | Finite setup, manifest, SQC1, exact timing oracle and interactive edit |
| labs/usb-descriptors | `af7300e19038` | Original Afterglow project for compatibility |

The pinned R07 check also reproduced its own reference, including straight and jump cases. R08 uses local controls and ordered points. It does not implement a remote control transport, continuously interpolated audio-rate ramps or a general file browser. A later board check can start with `@show 5`, close the serial session while powered, then inspect `@status`. Expect 109 BPM, four image IDs, increasing cue count and no resident Lua job.
