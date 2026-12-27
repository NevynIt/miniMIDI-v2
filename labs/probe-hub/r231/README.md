# R231 · Meter a block while analysing an earlier window

[Inspect the silent WebAssembly trace](https://ai.dweomyr.it/minimidi/probe-hub/#r231) · [API](meter.h) · [Golden vectors](golden.csv) · [Evidence](evidence.txt)

Select **Impulse**, block 1. Its peak is 32767 and RMS is 5792. Restart analysis and advance one slice, then process another block. The live peak drops to zero while the captured impulse and analysis position stay intact. The original window still produces a flat magnitude spectrum. At 48 kHz the tone peaks at bin 8 (3 kHz).

## Import

Compile meter.c and meter.h as C11. Link R207 memory.c with memory.h (86442b88bbe4343264970956275af80274d29577), R204 include/fw.h (1ce55d19b1374744b0a157f0f4a245b5cda60c47) and R208 numeric208.h and wave.inc (e559e604daeb65a6334a60b3876dcd236e1471a4). See pins for exact exports, NOTICE.md for table lineage. Plan 603a5a2, architecture 3a51b72. Reuses R26's frozen-window separation and R97's explicit mono PCM limits. R97 hardware and acoustic fixtures are outside this digital path.

```c
static _Alignas(64) mm_cell cells[4];
static const uint32_t wave[256] = {
#include "wave.inc"
};
static mm_arena arena;
static meter m;
static meter_source s = {.step=0x10000000u};
static mm_cell block;
static meter_level level;
/* Setup inside a function, check both returns */
if (!mm_init(&arena,cells,4) || !meter_init(&m,&arena,wave)) return false;
/* Optional test generator, then PB observation */
meter_generate(&s,wave,&block);
meter_pb(&m,&block,&level);
/* One separate RR turn */
meter_status result = meter_rr(&m);
```

One serialized owner, no concurrent PB and RR calls. Supply valid distinct objects and keep storage alive. Use a borrowed 32-sample mono PCM16 cell directly for a real tap. No retained caller pointers to input or level. No voice, event, queue, heap, output device or blocking sink. Four cells reserved once, reused by meter_rearm. Only read power indices below m.bin. Consume completed results before rearming. No overlapping windows or automatic queueing.

- **Source** computes 32 R208 table samples. Add a one-shot saturating impulse, then advance unsigned phase by step and step by delta modulo 2³². Sweep starts at 375 Hz and rises 23.4375 Hz per sample. Keep the aligned 1024-byte lookup table and code in internal SRAM for target deployment.
- **PB** reads exactly 32 samples and computes unsigned peak, rail count and floor RMS in raw PCM units. Rail counts include both signed endpoints, without claiming clipping. Energy fits 36 unsigned bits including 32 × 32768², accumulated in 64 bits. Integer root uses 16 trials. METER_FILL means this block was captured, including the fourth. Later calls return METER_FROZEN and continue metering. No spectrum work runs here.
- **RR** returns METER_FILL before four blocks. Each active call processes 16 samples of one bin in a rectangular 128-point real DFT. Eight calls per bin, 65 bins including DC and Nyquist, 520 calls total. METER_MORE until METER_READY, then idle at READY. Each signed component sums 128 rounded Q15 products in int32, each at most 32768 in magnitude. Truncate absolute components divided by 128 before squaring and summing in uint32. No doubling or gain correction. R208 sine table nominal gain 0.9. Browser bars show square root relative to the strongest completed bin. These are digital powers, not calibrated sound levels.

## Evidence and limits

Run `bash check.sh` here on the shared Linux host. It checks all manifest digests, independently derives golden.csv with Python and checks each magnitude against a floating DFT within three raw units. Cases 0–5 are impulse, sweep, tone, alternating rails, silence and constant −32768. Per case four rows give case, block, peak, RMS, rail count and 32 samples. Row index 4 gives all 65 powers. Native ASan/UBSan and WASM match all samples and bins, with one additional frozen PB call per RR turn. Tests also cover insufficient arena, missing table, saturation, phase increment wrap, premature rearm, guard cell and changing input throughout a frozen capture.

GNU Arm 12.2.1 -Os Thumb soft ABI freestanding, no jump tables, linked at 0x20000000 with no unresolved symbols. Unicorn M0 ISA approximation for M0+ and M33 reproduce all vectors. Complete fixture text including table 2172 / 2064 bytes, data 0, BSS 640. Arm meter 288, window 256, source 16, level 12, input 64 bytes. GCC stack estimates for generator 40 / 28, meter 56 / 36, RR 48 / 32 bytes, excluding caller and interrupts. See evidence.txt for code hashes. Bounded operations only. No physical timing, scheduler admission, acoustic or WCET claim.

In the lab checkout `bash check.sh --publish` embeds the compiled WASM. Run `/opt/browser-venv/bin/python browser.py http://CONTAINER_IP:8113` for muted Chromium at 360 and 1280 px on the hosted origin. Verified 24 block readings and 390 bins at each width, partial progress, live metering and completion. Repeat shared render and recovery tests on integration with PC, WASM and RP players.
