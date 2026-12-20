# R07 · Afterglow without a resident script

Run from labs/lua-runtime in the shared clone. No device or audio service is used.

```sh
bash r07/check.sh
bash r07/size.sh    # optional Arm object measurements
build-r07/play edit <r07/edit.lua >build-r07/live.csv
```

For an interactive turn run `build-r07/play edit >build-r07/live.csv`. At the prompt enter `mm.project.wire("keys2", "direct")` and EOF. Keep "chord" instead to see the three notes again in build-r07/notes.csv. The offline clock waits for input. This measures event order, not console latency.

## The project

[afterglow.lua](afterglow.lua) selects prepared Orbit and Velvet tokens, binds the triangle to filter CC74 and delay, wires the second keys input to the chord processor, loads [afterglow.sqc](afterglow.sqc) and arms transport. The host closes the whole Lua state before calling play. No timer, Lua callback, resident coroutine or polling loop remains. A console edit creates a fresh state. The sequencer owns scene requests, gates and curves. A failed start cannot launch a job. Individual edits are immediate, with no transaction rollback. [error.lua](error.lua) rejects an unknown instrument before start.

The standalone host follows the table registration in original miniMIDI 0554c95 src/mod_Lua.cpp and App.cpp. It uses vendored Lua 5.4.8 with only mm.project, a 32 KiB allocator ceiling and 20,000 instruction hook. It is an experiment for integration, not a Studio firmware change. The two accepted score names resolve to local fixtures. Treat the scores and program catalog as trusted project assets.

[score.py](score.py) reads af7300e19038 Studio AFTER.MMS, validates CRC, embedded script and image identities against [installed.json](installed.json) via check.sh. Studio SQP1 uses three slots where R04 expects eight. The converter expands per-track banks, remaps row destinations and preserves the 69 original events and 109 BPM. Track 7 was unused. Its 16 gated roots and octaves loop every eight bars and ignore scene switches. SQC1 has 72 cue rows for scene requests, minor switches, triangle lines and quarter-note brightness writes. The two-pass reference runs the original afterglow.lua with a synthetic sixteenth clock separately, only for verification. The original 24 ms polling jitter and print messages are deliberately omitted. The order of independent writes within a tick may change. The comparison checks multiplicity, value and absolute frame. Cue delivery precedes note attack.

## Evidence for Studio

[expected.csv](expected.csv) is the replay contract. Sort within run by absolute 48 kHz frame then order. One quarter is 2,880,000 ticks. MIDI ticks are reached positions, cue ticks are authored. MIDI a/b are data bytes. Parameter a/b are target and value. Other control values occupy a. The three Sweep columns apply to Glasshouse. Track -1 denotes a control or seek. Afterglow side 0 is chord and 1 is direct.

- Afterglow starts at frames 0 and 845505. All 688 actions match the reference across both passes. A D minor triad (50,53,57) releases at 46239. After 32 balanced triads, the fresh Lua edit at frame 1691010 sends only 50, released at 1737248. notes.csv columns are frame, status, key, velocity, side, filter, delay and brightness.
- [switch.lua](switch.lua) exercises glasshouse-1, sweep-1 and wiring-1 through the same bindings. At frame 288000 tick 34560000, orders 17–24 deliver tempo, Glass 11, Echo 21, group B, pan -8000, PC42, CC74=96 and C5. The group stages the insert and both cables once before begin. Colour at 288124 is offset 28 of 48. Jump at 96000 lands on A4 with Felt 10, Room 20 and guest A. No chase. All 49 straight and 15 jump rows match timing and controls. The separate pinned R06 replay also compares complete trace and windows byte for byte at widths 48 and 64 including pending and recovery. No handoff discrepancies.
- Host Lua allocator peaks were 8049 B setup and 6489 B stdin edit, both returning to zero. Object checks on Arm Thumb soft-float Cortex-M33 and M0+ give player 77608 B, cue track 10272 B and Fixed16 Patchbay 42456 B. The 5449 B score can stream from a read-only source. No SD or PSRAM required. These are component sizes only. RP2350 stock 520 KiB and planned 8 MiB PSRAM timing, flash footprint, stacks, contention and complete firmware fit remain unmeasured.

The score player, sparse Sweep mapping and aligned Patchbay group are the real pinned C++ implementations. Installed programs are represented by prepared tokens and a numerical insert marker. The monophonic chord sink models root, third and fifth. Other Orbit tracks are traced at sequencer output. The harness does not execute synth or effect bytecode, render audio, or model overlapping held chord edits. For Studio, resolve the four identities to prepared images before start, map lanes 3–6 to scene, minor, triangle and brightness, and preserve the group publication boundary. No physical use or publishing.
