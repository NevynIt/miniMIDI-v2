# R245 · Phase garden

[Play the same chord through three algorithms](https://ai.dweomyr.it/minimidi/dsp-vm/fm245.html). Four voices, 32 frames at 48 kHz. Does the shape of the six-operator graph change compiled work? In these traces three pairs used fewer instruction callbacks than one chain. This comparison says nothing about worst-case cycles or sustainable polyphony.

| Integer frequency ratios | M0+ attack / next | M33 attack / next |
|---|---:|---:|
| 2 → 1 | 22354 / 22039 | 15090 / 14948 |
| 7 → 4 → 5 → 3 → 2 → 1 | 46172 / 45491 | 31744 / 31404 |
| 7 → 4, 5 → 3, 2 → 1 | 43208 / 42781 | 29168 / 28989 |

## FW-P09 v1 import

Compile fm.c with fm.h and include R204/include (1ce55d19b137), R207 (86442b88bbe4), R208 (e559e604daeb), R229 (e871644d149c). See pins for exact package manifests. Use R229 synth.c for the two tables once, with section GC. The provider has no imports. It inlines R208 interpolation and R229 envelopes and adapts R16 and R159 FM2, R35 shared LUT and R132 Atlas integer ratios. See the lab notice. No rack or VM required.

Zero fm245, bind immutable SRAM copies of p229_wave and p229_pitch, choose graph 0–2, depth and feedback 0–127. Bind a fresh exclusive mono Q15 output each window. Call pb245 and publish only on 32. Invalid configurations or events return zero before mutation. See fixture.c and take.c. Supply 0–4 ordered note messages at the block edge. Channels 1–4 directly address slots. Reattack resets the slot. Matching Note Off or zero velocity releases it. Group reset between windows for Panic. Scheduling and general allocation remain external.

One wrapping phase per voice locks operator ratios. This FM family uses phase modulation. The top operator feeds itself with one sample of delay. In pairs only the 7× operator has feedback. Pair weights are 1:1:2. The two shared envelope shapes reach full level in 32 modulation and 64 carrier samples. Full release takes 2048 samples. No antialias filter. Abrupt graph edits can click. A full window executes at most 128 voice ticks and 768 lookups. Four slots are a structural limit.

## Reproduce

Run bash build.sh with sibling Firmware packages, Arm GNU, emsdk, Node and Python Unicorn 2.1.4 (local R132 tools fallback). Host UBSan, independent integer reference over 192 simultaneous-attack samples, R229 duo comparison, invalid graph/channel/burst and native/WASM parity. golden.sha256 pins three concatenated cases. Each contains 64 int16 simultaneous samples, 48000 int16 rolled samples, then 1500 rows of four uint32 values (first phase, amplitude, modulation envelope, active voices), little endian. Run node browser.cjs for muted checks against the hosted origin. External sign-in required.

trace.py follows the R252 Unicorn approach. Execute Thumb ELFs linked into SRAM at 0x20000000. M0+ uses the Cortex-M0 emulator model, M33 uses Cortex-M33. Four simultaneous attacks at depth 80 and feedback 32 then one event-free call. Only pb245 and callees are counted. Each call checks PCM, phase and envelopes. The staged out/<cpu>-<graph>-<block>.pc.gz files contain gzip-compressed little-endian uint32 instruction addresses in execution order. Pair with out/<cpu>.asm and ELF. The browser plays a separate rolled chord and displays fixed attack trace counts.

Arm GNU -Os Thumb soft ABI M0+ / M33 text 942 / 882 B, zero provider data/BSS or heap. Static PB stack chain 96 / 92 B before caller and interrupt margin. Shared SRAM tables 1536 B, instance 96 B including four 20 B voices, output 64 B. Test ELF text including tables and fixture 2572 / 2508 B, BSS 160 B. No physical clock, bus, timing or strict qualification. Recheck final placement and replay note, render and panic cases on adopting MCU, desktop and browser builds. Existing players unchanged.
