# R16 · FM block and memory budgets

Use [the physical measurements](results/bench.csv) with the R22 solo score and Fixed16 arithmetic in this checkout. [How to replay](README.md#how-to-reproduce-it) covers the offline commands. The tests used the isolated RP2350B, one M33, internal SRAM and a simulated slot clock. The board was [released silently](results/handback.txt). These inputs are ready for a future assignment.

## R17 · What to load

Try one **32-frame FM voice with envelope and accumulation**. At 30 voices the [compiled block](fused.cpp) saved 145 µs per peak job relative to the resolved chain and 38 µs relative to per-sample native calls. Keep the note allocator, shared colour control and scheduling in the host. A native block needs no knowledge of the physical cables.

| 30 voices at 150 MHz, idle buses | Peak synthesis | Peak job | p99 job | Capture |
|---|---:|---:|---:|---|
| Full script | 1,016 µs | 1,062 µs | — | Stopped after 611 slots |
| VM dispatch of `native fm2` | 2,150 µs | 2,190 µs | — | Stopped after 1,103 slots |
| Same assembly resolved once | 576 µs | 653 µs | 619 µs | Complete |
| Direct native call each sample | 469 µs | 546 µs | 511 µs | Complete |
| Compiled block | 432 µs | 508 µs | 474 µs | Complete |

Overload peaks describe the prefix only. The first two modes stopped before they could play the complete score. For the other three, the peaks compare equal work. Each mode includes the same voice bank and mixer. The chain also moves register state into the VM and reads a private output window. The saving includes this difference.

- **Reproduction key** — UTC `20261220T095045.684529Z`, mode 4, width 10, 30 voices. Generate the complete reference with `build-r16/reference 30` from the DSP lab, redirecting stdout to a file. Expect 105,600 signed little-endian 16-bit mono samples, first nonzero frame 19,297 and peak 21,381. The rolling hash is `f48792b7`. The 86,400-sample suffix from frame 19,200 has SHA-256 `c7ea4f40a44e529619cee26ae2d7ceff2d55e69689ad51e71e08952dfba2f61e`.
- **State** — [Voice::play](../spread/spread.hpp) initializes six 32-bit words. Each triple holds phase, phase increment and amount. The compiled function receives their address, a mutable unsigned Q11 envelope, a held flag and a shared 32-element signed 32-bit accumulation buffer. It advances the two phases and envelope in place. The host owns the voice ID and clears the sum once per block. Keep those data and the table in SRAM.
- **Build** — RP2350 Arm secure profile, GNU Arm 12.2.1, SDK 2.1.1 at `bddd20f928ce`. The kernel uses `-O3 -mcpu=cortex-m33 -mthumb -march=armv8-m.main+fp+dsp -mfloat-abi=softfp -mcmse -std=gnu++20`. [CMake](CMakeLists.txt) also pins 32-bit phase, rounded 15-bit FM interpolation weights and Fixed16. Only program.cpp uses `-Os`.
- **Relocation** — The 232-byte kernel starts at `0x2000a3cc` in this image. The object section for `r16::fused` has exactly one `R_ARM_ABS32` at offset `0xe0`, pointing at the 1,024-byte packed FM table linked at `0x2001740c`. There are no calls to external helpers in this function. This finding applies to the kernel alone. The translation unit includes the native registry. [verify.py](verify.py) checks this object and the [linked symbols](results/placement.csv).

For a first module, pass a versioned context with a table pointer or resolve that reference during linking. The linked bytes contain a fixed address. Recheck the object and measure the extra call and table access after changing the interface. R16 used a statically linked function throughout. Loading, relocation at runtime, privilege, swap safety, failure recovery and helper imports remain open.

## R28 · What to reserve

**Budget the whole job.** At 48 kHz one 32-frame job has 666.67 µs. The following rows use SRAM execution and both concurrent DMA streams. Each reached all 3,300 slots without a missed delivery. Free time is arithmetic headroom before extra interrupts, transport or effects.

| Path | Example UTC on 20 Dec 2026 | Peak job | Time left | Rolling hash |
|---|---|---:|---:|---|
| VM calling fm2, 8 voices | 09:53:09.172413 | 614 µs | 52.7 µs | `c77815f1` |
| Chain, 24 | 09:55:14.097478 | 525 µs | 141.7 µs | `ad53e0bd` |
| Chain, 30 | 09:53:35.518983 | 654 µs | 12.7 µs | `f48792b7` |
| Direct, 30 | 09:53:38.058214 | 546 µs | 120.7 µs | `f48792b7` |
| Compiled, 30 | 09:53:40.567249 | 509 µs | 157.7 µs | `f48792b7` |

For example, an **assumed** extra 100 µs effect would exceed the 30-voice chain budget by 87.3 µs. Reducing the chain to 24 voices leaves 41.7 µs. Keeping 30 and compiling the block leaves 57.7 µs. This is a placement illustration. R16 timed no reverb.

[Two DMA channels and timers](traffic.hpp) supplied the artificial load. At 150 MHz, 32-bit reads every 128 and 512 cycles request 4.6875 MB/s SRAM and 1.171875 MB/s flash. Both streams wrap after 32 KiB and write to separate SRAM words. The 30-voice compiled example moved 2,578,185 SRAM and 644,548 flash words. These channels belong to the stress test. The synth used no physical TDM channels. One 1,024-byte wire slot represents 32 frames × 16 channels × 2 bytes. The simulated transport reserves three rings of eight slots apiece. USB CDC recovery was serviced between jobs.

### Measured and linked bytes

| Image | SRAM load bytes | XIP bytes | Static SRAM through BSS | Render stack watermark |
|---|---:|---:|---:|---:|
| Physical comparison image | 119,012 | 6,320 | 351,832 | 1,896 |
| Script alone | 114,508 | 0 | 343,636 | 1,896 |
| VM calling fm2 | 111,980 | 0 | 343,636 | 1,896 |
| Chain alone | 98,228 | 0 | 327,252 | 1,752 |
| Direct alone | 76,276 | 0 | 310,856 | 1,752 |
| Compiled alone | 76,252 | 0 | 310,856 | 1,752 |

The last five rows combine [size-only re-links](results/footprint.csv) with stack observations for that mode **in the comparison image**. [footprint.py](footprint.py) pins one SRAM path, discards unreferenced sections and retains the harness. Storing each raw RAM payload in flash would cost at least the load bytes before headers and alignment. The physical trial loaded directly into RAM. Its separate XIP fragment temporarily occupied two erased sectors, 8,192 bytes total. The installed R33 image is unchanged.

- The static span includes the load bytes, alignment, 172,800 bytes of PCM capture, 26,400 bytes of timing, 24,576 bytes of rings, 1,024 bytes of staging and an 11,636-byte node. The node includes a fixed 1,600-byte bank for all 48 positions. Each voice uses 24 bytes of operator state plus 8 for ID and envelope. Cutting the playback limit alone frees no bank space.
- The [VM test](engine.cpp) time-shares one workspace per program across voices. The VM object is 2,140 bytes including the experimental instruction span. Program metadata is 7,120 bytes before dynamic arrays. The heap break started 4,520 bytes above the linker end, grew by 8,192 for the pair and 12,288 for the script, and stayed at 25,000 with both cached. Those increments include allocator behaviour. No take changed the break during rendering.
- Subtract 351,832 static, 25,000 heap and 8,192 reserved stack from 532,480 internal bytes. The remaining 147,456 bytes describe this trial, including measurement buffers. Stack painting leaves a 64-byte margin at each end of the unused area. The take includes interrupts and harness frames. Setup peaked at 1,020 bytes separately. These watermarks do not bound startup or future firmware.
- **PSRAM model only.** Fitted capacity on this board is unconfirmed. Keep the hot path viable with zero external RAM. An 8 MiB pool can hold 4,096 chunks of 2 KiB before reservations. One such chunk per slot needs 3.072 MB/s. At an assumed 20 MB/s a blocking copy takes 102.4 µs. On top of the measured idle-bus peaks this leaves 39.3 µs for the 24-voice chain and 56.3 µs for 30 compiled voices. The 30-voice chain runs 88.7 µs over. [Sensitivity at 10, 20 and 40 MB/s](results/psram.csv) assumes no setup or overlap. External RAM latency and shared QMI traffic need a board with confirmed PSRAM.

## Trace reader

Read [bench.csv](results/bench.csv) in file order. Each row consumes `slots` consecutive records in the decompressed [timing.bin.gz](results/timing.bin.gz). Each little-endian `<HHHH` record contains job time, start lag, synthesis and mix in µs. Slot numbers start at zero.

- `mode` 0–4 follows the five paths in table order. For modes 0 and 1, `text` selects dispatch and `data` selects instruction storage. Zero means SRAM, one means flash. The other modes bypass bytecode fetch. `bus` is a mask with bit 0 for SRAM traffic and bit 1 for flash traffic. `hits` and `accesses` count all XIP traffic. `cmd` and `qmi` are hex register values.
- `requested` is the render cap, `voices` the observed peak active count and `width` the number of triplets in the score. `hz` and `khz` report the configured clock in Hz and the frequency counter in kHz.
- `work`, `synth`, `mix` and `maxLag` are maxima. `worst` is the largest paired lag plus work. `total`, `render` and `mixing` are sums. `elapsed` includes waiting. `slow` counts jobs over 666 µs. `firstSlow` is −1 if none. `late` counts missed publications at the pre-copy guard. The two counts answer different questions.
- `before`, `heap`, `setup` and `stack` are bytes. `hash` covers every computed sample. `sha256` covers only the captured suffix. A stopped row certifies exactly its prefix. [evidence.py](evidence.py) reconstructs those prefixes and checks timing totals against the raw records.
