# R17 → R32 · One host, two native slots

The [physical measurements](README.md) support **one position-independent voice entry per 32 frames**. Keep the 4 KiB executable pair and the host's current voice state in internal SRAM. A combined deployment still needs measured full-system margins and an agreed trust policy.

## Repeat the Studio test

Run `bash r17/check.sh` from the DSP lab. [integrate.py](integrate.py) overlays R18 from DSP revision `1528aefc949d` and this instrument on the R08 Studio archived at `68a258cb8d29`. The output is a private combined RP2350 Arm link and its desktop and WASM counterparts. **Keep the combined ELF offline.** The USB-only device used [a separate no-flash timing harness](work.cpp) sharing the loader and guests. It returned to [confirmed idle R33](results/handback.txt).

[studio.cjs](studio.cjs) uses Studio commands. Choose `show 1`, `quiet`, `wire 0 1`, `audio 2 3`, `master 100`, `quiet`. Send one request between 64-frame calls at 48 kHz. `OK` acknowledges queuing. Read `native status` after rendering for the result. The request runs on the render owner before that block's notes.

| Request or event | Expected |
|---|---|
| `native on` then note 60, velocity 96 on cable 1 | Synth A plays Glass. Active 1, error 0, pending 0. |
| CC74 46 and CC71 96 | Set base colour and extra Wire modulation. |
| `native wire` or `native mist` | Stage the relocated or position-independent Wire. Glass continues. |
| `native swap` | Switch to active 2 or 3. No new note required. |
| `native hard` or `native m0` | Error 3 or 2. Preserve active and standby. |
| `native swap` | Previous slot resumes using current phases and envelopes. |
| Note off then `native off` | Allow the 2,048-frame tail before leaving the native desk. Recall also clears both slots. |

This optional six-voice desk accepts notes 48–84, uses round-robin replacement and shares the mixer with Synth B and the effects. R18 edit mode and the native desk are alternatives. Enter on a quiet Synth A. While native is active the original VM lane can continue processing its existing state in the background. Stage only into the inactive slot. Each successful stage replaces that slot's previous rollback candidate. Invalid loads leave it intact.

## Reproduction keys and budget

- R16 `5d5c7c4d0dad`, [reference contract](../r16/HANDOFF.md). The same whole-score hash at 30 voices is `f48792b7`. In [bench.csv](results/bench.csv), mode 0 is fixed Glass, 1 relocated Wire, 2 and 3 identical movable Wire at A and B, 4 bright Wire, 5 live changes, 6 neutral changes, 7 a late file, 8 six rejected loads.
- `build-r17/host 30 5` emits signed 16-bit little-endian mono on stdout. Redirect to a private file. The four changes at input slots 1200, 1410, 1900 and 2520 reach the mix three slots later. For example, the first is audible in the computed signal from frame 38,496. Expect `9032eb81`, 561 µs worst job and zero misses in the measured take. Mode 6 swaps with zero helper depth and reproduces the reference. Mode 7 attempts at 1200 and loads at 1201 without chasing.
- [Maps](results/unified.csv) show 1,471,872 bytes of flash and a 185,820-byte static SRAM span. Relative to R18 that adds 13,920 flash and 4,940 static bytes, including test fixtures and alignment. The linker also excludes two 2,048-byte slots at 0x2007d000 and 0x2007d800 from the heap. The remaining heap span is 326,180 bytes before allocations. The 2,072-byte Arm loader includes one 2 KiB staging page. The RAM trial adds a 12,288-byte simulated card. The combined build carries five approved pages in its image.
- R13 `f1aa73505295`, [page replay](results/readiness.csv). At 12 blocks of lead, all tested reads plus staging fit 8 ms. This assumes independent background service. Never wait for SD inside render. A delayed request retains the old sound.
- **8 MiB PSRAM model.** Up to 4,096 cold 2 KiB pages before reservations. Active playback needs zero external RAM. [Sensitivity](results/model.csv) adds an extra blocking page copy at 10, 20 or 40 MB/s to the measured 561 µs swap peak. A 1 µs proxy comes from the R16 static 30-voice job with simultaneous flash and SRAM DMA, 509 versus 508 µs. At 20 MB/s the model leaves 2.3 µs. Cache ahead outside render. Flash contention, external RAM arbitration, real SD service and full Studio cost together remain unverified.

## Boundaries for integration

The card is disposable. [pack.py](pack.py) inspects six known builds, including two negatives and a hang fixture reserved for the physical recovery harness. Host code compiles with the same Arm ISA and base calling convention. The instrument receives pointers only for the duration of a call. No symbol resolver, allocation, movable data state, file parsing or cross-core synchronization inside the guest. The current cue model stages on the render owner. Moving more work to another core needs a measured publication protocol.

This loader demonstrates trusted modules with firmware privileges. Preserve the ROM watchdog and explicit serial BOOTSEL when evaluating any new unprobed hardware image. The hang test recovered control by losing volatile state. Do not retry a failing module on boot. Production installation, persistence, mixed workloads and accepting independently supplied code are separate decisions.
