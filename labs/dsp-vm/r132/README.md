# Atlas · 128 native FM programs in 64 KiB

**[Play Atlas](https://ai.dweomyr.it/minimidi/dsp-vm/atlas.html)** · [R133 handoff](HANDOFF.md) · [Pack and ABI](PACK.md) · [Rebuild](verify.sh)

Choose **Enable sound → Hold D minor → Try Neon Brass**. Play a reply with A–K. The gold page belongs to Felt Organ. It has to stay until the last note fades.

- **Fill the pool → Recall first** while holding the chord. The original sound is still in memory.
- Release, wait for the voices to reach zero and repeat. This time the player fetches Felt Organ again.
- **Fail a read** damages a disposable copy. The instrument keeps playing. **Panic** stops the voices.
- **Flip an FM connection** to move between compiled routings. **Play the switch** starts a fresh, five-second performance.

## The performance

The [R99 score](../r99/results/score.csv) supplies all 24 events from its two pitched strips at their original 48 kHz offsets. Atlas replaces their timbres. The kit is outside the comparison. The first attack starts 28 frames into block zero. Program IDs below start at zero. The web panel numbers sounds from one.

| Time | Change | What keeps playing |
|---|---|---|
| 2.000 s | Hold D4, F4, A4 | Felt Organ on page 0 |
| 2.100 → 2.250 s | Read Neon Brass, link it and wait until the scheduled block | Three organ notes under the new C5 on page 3 |
| 2.400–2.525 s | Select programs 1–126 at one per block | Both owners are protected, including the C5 release |
| 2.950 → 3.000 s | Recall Felt Organ for A5 | Cache hit, no read or relocation |
| 3.125 s | Neon Brass selected again | Three organ tails and the held A5 still run the old code |
| 3.320–3.445 s | Repeat the sweep | Page 0 is reclaimed at 3.380 s after the last organ tail |
| 3.460 → 3.500 s | Reload Felt Organ into page 13 and play D4 | The preceding F4 keeps its own voice |

[Trace](results/trace.csv) · The two bursts put pressure on eviction. A physical reader has no obligation to sustain 1,000 changes per second. The 150 ms and 50 ms waits above are musical scheduling choices.

**240,000 samples matched** the independent fixed score, including releases. The five-second run made 258 selections including initial activation, 257 object loads including two shared objects, 510 relocation writes, three cache hits and 193 evictions. Peak polyphony was four. Peak sample magnitude was 4,005. Zero dropped notes, clipped samples or silent 48-frame blocks in the sustained passage. Intentional rests elsewhere are preserved.

## What was measured

| Evidence | Result | Boundary |
|---|---|---|
| [Host](results/host.txt) | 0/5,000 misses at 1 ms. Worst render 29.109 µs. Worst setup plus render 40.349 µs. | Linux x86-64, GCC 12.2, fixed graph dispatch, warm OS file cache |
| [Alpha ELF on Unicorn](results/arm.txt) | 240,000 concert samples and 49,152 audition samples exact. CPU executed code on 63 different SRAM pages in the scan. | Actual M33 machine code, no cycle estimates or peripheral model |
| [Browser](results/browser.txt) | Shipped WASM matched the same PCM. All 128 manual attacks reproduced their waveform. | Verified Arm pack as data. Fixed C++ graph dispatch. No Arm execution in a browser |
| [Alpha cross-build](results/player.sha256) | 76,248 B flash image including 7,660 B initialized data. SRAM through BSS 85,312 B including pool and alignment. | 2,048 B minimum heap and 8,192 B stack reserved separately. Internal memory only |

The firmware contains **none of the 130 stored bodies**. The [CPU test](emulate.py) maps the FAT image read-only and non-executable, initializes the actual ELF data section and calls the linked loader and render functions. It checks every output sample. Stack paint reached 1,792 B in these calls, excluding SDK boot, USB, IRQs and any physical host worker. The [fixed renderer](test.cpp) chooses the intended program explicitly for each note and mixes in independent 37-frame segments. It shares the operator math with Alpha. This checks the loader, relocation, program selection, mixing and note lifetime. Independent validation of the synthesis formula is outside that comparison.

### Time to the first block

Medians in microseconds across 101 [host trials](results/latency.csv). One D4 attack at velocity 96. Mounted, verified session, no quantization wait. Total includes bookkeeping. Columns are timed separately and the shortest stages approach clock overhead.

| Pool state | Root read + check | Shared reads + checks | Place + link | Commit | Attack + render | Total |
|---|---:|---:|---:|---:|---:|---:|
| Empty | 4.38 | 8.44 | 0.15 | 0.02 | 0.34 | 13.52 |
| Already linked | 0 | 0 | 0 | 0.02 | 0.32 | 0.41 |
| Evicted root | 4.39 | 0 | 0.12 | 0.02 | 0.34 | 4.99 |

The first cold session preparation including manifest and commit inspection took 37.339 µs on this host. The Felt Organ D4 phase starts at zero and the first nonzero sample is frame 1. Physical USB latency, end-to-end voice limits and actual 48-frame deadline margins belong to R133.

### Working set and ownership

Seven possible links between adjacent operators select 128 distinct eight-operator FM graphs. Every graph has a different machine-code body and a different D4 attack. Felt Organ mixes eight carriers. Neon Brass chains all eight into one carrier. The names are browsing labels. Two level presets are separate data and add zero programs.

| Programs | Unique code incl. envelope | Stored index | Firmware digest list incl. manifest | Live pages | Stage |
|---:|---:|---:|---:|---:|---:|
| 8 | 4,716 B | 640 B | 352 B | 10 | 1,092 B |
| 32 | 18,100 B | 2,176 B | 1,120 B | 34 | 1,092 B |
| 62 | 34,796 B | 4,096 B | 2,080 B | 64 | 1,092 B |
| 128 | 70,788 B | 8,320 B | 4,192 B | 64 | 1,092 B |

[Growth by catalogue prefix](results/growth.csv) uses the measured object lengths, one 64-byte row and one 32-byte pin per object. Only the complete pack is shipped. The two persistent pages contain the 1,024-byte sine table and 128-byte envelope. The other 62 each hold one graph. The 70,660 B of graph code alone exceeds the entire pool. Relocation records, table, presets, level data and page padding are excluded from executable bytes.

[Library](library.hpp) reuses the [R35](../r35/pool.hpp) allocator and Thumb import convention. [R36](../r36/README.md) measured a 1,243.5 µs worst case for moving, linking and rendering on the original setup path. These small objects never move a sounding page. Setup replaces the least recently selected idle program. Each voice holds its own slot through zero envelope, following the [R18](../r18/README.md) handover rule. Setup retires expired voices and publishes a complete replacement only at a block boundary. This experiment uses one-page roots and two known imports. It does not cover arbitrary link graphs or multi-page guest compaction.

The 1,092 B stage includes the row, 1,024-byte input window and session token. The player costs 2,292 B including that stage, layout, eight voice records and counters, plus the 65,536 B arena. The concert harness brings the player to 2,408 B. FatFs state, reader, optional sector map and call stack are separate.

### Storage, stalls and rejection

The [builder](prepare.sh) pins R90's folder model and R91's commit and snapshot path. The file-backed media are disposable. The host playback test recorded zero writes. Each trusted row binds target, ABI, imports and the payload SHA-256. Firmware pins the row independently. Native code has firmware privileges. There is no user code upload path.

- [Folder trials](results/folder.txt) used the exact R103 read-only FatFs configuration with an ordinary and a deliberately scattered index. Worst new selection took 46 sectors, 23 with seek enabled, or 3 with a session-only sector map. The map costs 1,660 B and a 1,630-sector preflight. A hit used zero sectors. Sector counts are fixture-specific. See the [integration notes](HANDOFF.md) before choosing that tradeoff.
- [Threaded tests](latency.cpp) blocked a real file read on the storage thread three times for 75 ticks each. All 225 render calls stayed below 1 ms. A late program switched only when ready. Cancellation followed by an identical request and Panic both discarded obsolete completions. A second deterministic test checked the old voice at tick 10 and the new attack at tick 75.
- Missing envelope, altered code or row, wrong ABI or target, detached media, no space with 60 pages reserved and two live instruments, cancellation and Panic all have [assertions](test.cpp). The resident triangle covers the first failed load. Later failures keep the selected program. Space returns after the tail and retry succeeds. No automatic retry.

## Reproduce

From `labs/dsp-vm` run `bash r132/verify.sh` with the local toolchain in [HANDOFF.md](HANDOFF.md), Pico SDK 2.1.1, Emscripten and [Unicorn 2.1.4](../r35/requirements.txt). Build artifacts stay in `build-r132`. The host checks also passed under AddressSanitizer and UndefinedBehaviorSanitizer.

For the whole lab use `bash tools/web.sh`. For a refreshed Atlas build after verification on the existing lab, run `python3 tools/web_assets.py`. Run `node r132/wasm.cjs`, then `node r132/browser.cjs http://172.28.0.2:8101/` and `node tests/sound.cjs http://172.28.0.2:8101/` against the serving lab address. The browser tests mute the process and separately zero the output gain. No hardware, physical playback, microphones or personal libraries are used.
