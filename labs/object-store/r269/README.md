# R269 · FW-P24 v1 · Stream and prefetch manager

Can a 32-frame job keep using staged data while the transfer service stalls, then either recover or fail predictably? **Offline functional pass** for the mono, unit-rate profile. Service gaps and SRAM both matter. The experiment does not admit a real-time target.

[Try Lead time](https://ai.dweomyr.it/minimidi/object-store/?prefetch) · [Acceptance log](evidence.txt) · [All runs](golden.csv) · [Browser check](browser.txt)

Start with 40 ms and 5 KiB. Five silent blocks appear. Try first passing size, then defer 32 audio ticks. Switch to Record and compare abort with flushed. The demo runs the same C replay compiled to WebAssembly. Open index.html for the portable version. Muted Chromium verified the deployed Labs origin on port 8105 including the earlier pages. The authenticated public edge was outside scope.

## Measurement

One 48 kHz mono S16LE lane consumes or produces 64 bytes per 32-frame tick. Every run lasts 512 ticks (341.33 ms) plus preparation and drain. No MIDI events, additional voices or source conversion. A dedicated R238 store has one transfer in flight. Playback primes to capacity, then starts refilling at capacity minus 16 blocks. Recording starts draining at 16 occupied blocks and aims for one. The first 16 blocks provide room for one full batch in either direction.

| Single inserted stall | First passing ring, two turns/tick | With 32 full ticks deferred | One-turn playback, no deferral |
|---|---:|---:|---:|
| 0 ms | 2 KiB | 4 KiB | 7 KiB |
| 10 ms | 3 KiB | 5 KiB | 8 KiB |
| 20 ms | 4 KiB | 6 KiB | 9 KiB |
| 40 ms | 6 KiB | 8 KiB | 10 KiB |
| 60 ms | 8 KiB | 10 KiB | 12 KiB |
| 80 ms | 10 KiB | 12 KiB | 13 KiB |

Two-turn values match for input and output. Capacities sampled every 1 KiB from 2 through 16 KiB. At 40 ms the first passing ring holds 96 blocks (64 ms) with 80 blocks of lead or free space at the trigger. Deferring 32 ticks denies 64 turns in the two-turn profile. At 6 KiB this adds 21 silent blocks or aborts the take.

One full transfer takes 19 granted turns including submit, take, 16 copies and publication with poll/retire. Two grants after each PB cover submit and take on the trigger tick. After the inserted delay another nine ticks cover the remaining 17 turns. For this single-gap test the required reserve at trigger is gap + deferred ticks + 9 blocks. [limits.py](limits.py) checks playback misses and recorder failures against this rule for all 5,760 two-turn trials. One grant per tick cannot sustain one block per tick indefinitely because every transfer has overhead. A finite replay pass can mask depletion.

The first take samples a one-shot R238 delay of gap × grants. RR deferral suppresses all grants starting at tick 16 + gap for 0, 8 or 32 ticks. At one grant per tick this can defer the take or the last delay turn. This is a deterministic grant model, independent of R214 timing. Real storage gaps may recur or last indefinitely. R138/R140 motivated the stall and budget tests. Their PCM24 rates and hardware timing are separate.

## Import and ownership

Source plan 603a5a2, architecture 3a51b72 chapters 04 and 08. Import stream269.c and stream269.h at labs/object-store/r269 on labs/object-store, revision in REVISION. C11 with C++ linkage guards. Use these pinned providers, with each folder on the include path.

| Dependency | Pin | Files |
|---|---|---|
| R238 | e39d61109160391fd1ee7387b5753740ed17749b | storage238.c/h and optional file238.h |
| R215 | c8a64a4b3b1fbe6b90357ff602d23dd0dd3e546c | async215.c/h |
| R207 | 86442b88bbe4343264970956275af80274d29577 | memory.c/h |
| R204 | 1ce55d19b1374744b0a157f0f4a245b5cda60c47 | include/fw.h, fixture and runner for tests only |

- One serialized scheduling owner per instance. Dedicate an initialized, mounted, quiescent R238 store and distinct caller-owned internal SRAM ring. Never reuse live descriptors or loaned storage. No other request producer. File worker is the only concurrent side. Bind mapped storage with st_mount or use [named269.h](named269.h) for a trusted local filename off the scheduling lane. The fixture uses R238 stdio in place of optional R264/L06. Source lengths, offsets, PCM format and aligned start blocks are the caller's responsibility.
- [check.c](check.c) is the worked example. Call p24_open with staging bytes, source byte offset, length in blocks, low/high watermarks in blocks, writer and loop flags. Up to 256 whole blocks, 0 < low < high ≤ capacity. Only playback loops. Pump p24_service once per granted turn independently of PB. It includes st_step when needed. For files, also run st_worker with st_stdio outside scheduled work. Neither scheduler entry calls stdio.
- Wait across turns for READY. Call p24_arm at a future multiple of 32. Call p24_block exactly once at each consecutive absolute frame tick, with a separate 64-byte buffer. The buffer is output for playback and input for recording. Before start the reader returns silence without advancing. A missed start fails. After start a missing read returns false, zeros the block and holds the cursor. A full writer aborts the candidate. Keep serving through ABORT until ERROR and zero pending. A removed medium invalidates the session. A pending file operation must acknowledge before reuse.
- p24_stop on playback cancels any in-flight loan. Keep servicing until DONE and pending zero. Only then seek by source block, prime again and re-arm. Reaching EOF ends a finite read or wraps a loop. The ring and source wrap independently. Writer stop or length limit enters DRAIN. Keep serving through the final partial write and FIFO flush. Only DONE with zero pending and flush true qualifies for separate candidate verification. A file flush is fflush, without power-loss durability. Never replace a live take in place.

## Reproduce

Run `bash check.sh` here with the sibling providers under /mnt/data/Firmware or set FIRMWARE. It verifies all four manifests, GCC native and Emscripten WASM replay, address/undefined sanitizers, R204 fixture, Arm objects and the reserve rule. Binary comparison requires the matching toolchain. Only maintainers replacing references should pass seed. Run `python3 embed.py` to regenerate the standalone page and `node browser.cjs` against the live Object Store lab. The normal web/build.py integrates the page. refresh.py consumes a pre-R269 R238 home snapshot for an incremental local refresh.

The 8,640 trials cover every integral block delay from 0 to 61 plus 90 and 120, three deferrals, 15 capacities and three profiles. Modes 0/1/2 mean two-turn playback, two-turn recording and one-turn playback. Native and WASM compare each miss count and a rolling 32-bit hash over 512 rows (frame, occupied, pending, position, misses, grants, state). Trace source byte k in block i is (1 + 29i + 3k) modulo 256. Playback checks every byte including zeros on misses. Successful writers verify every byte after drain. Separate tests use the R161 original MIT Wood.wav via R238, a 37-block ring against 50 source blocks, seek and delayed acknowledgement, short final drain and flush failure. MIT notices in LICENSE.txt.

## Limits for Q07 and G01

PB performs a single 64-byte copy or silence fill, no storage call. Service submits at most one 16-block contiguous request or does one HAL step, one poll and at most one retirement, plus cancellation on abort. No retry loop. The R238 step moves at most 64 bytes. One reserved token suffices here. Additional streams need their own budgets. RR and mandatory service differ in the guaranteed grant schedule.

Arm GCC 12.2.1 Thumb -Os freestanding stream269.o text 1,264/1,220 bytes for M0+/M33, zero data/BSS. No heap. Add 80 B descriptor, 268 B store, 256 B arena, ring, distinct 64 B PB buffer and stack. Host descriptor 88 B. PB stack frames 32/16 B include local zero-stack helpers. Service frame 56 B before callees. A conservative submit path sums 56 + 64 + 32 + 32 B M0+ or 56 + 64 + 32 + 36 B M33 from R238/R215 frame reports. Setup alone references memset. Keep PB code, literals, descriptor, HAL session fields, stack and ring in internal SRAM. Linked placement, actual scheduler grants, clock, interrupt and bus interference, emulator counts, cycles and WCET are unqualified. No hardware run. Shared replay checks 4–6 cover playback, recovery and recording across future consumers. No shared player behaviour changed.
