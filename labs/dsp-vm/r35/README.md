# R35 · Make room for the VM

[Try the page manager](https://ai.dweomyr.it/minimidi/dsp-vm/pool.html) · [Firmware handoff](HANDOFF.md) · [R17 physical baseline](../r17/README.md)

[R36 measured the pool on the physical RP2350](../r36/README.md), including two ways to validate and move the same components.

**One KiB works as an allocation unit.** A sound can span several adjacent pages. The four FM algorithms together need three pages. Their four short VM programs share one interpreter. All eight entry points together need sixteen pages.

Try **Load VM → Compact → Load VM**. Switch on the remaining three VM entries. The free count stays at 18. Tap a grey group to remove it, or try **Separate** to unload one FM algorithm at a time.

```text
64 × 1 KiB      after removing alternate groups       31 free · largest gap 6
...FFFDDDDDD......DDDDDD......DDDDDD......DDDDDD......DDDDDD....
                after setup compaction               31 free · largest gap 31
FFFDDDDDDDDDDDDDDDDDDDDDDDDDDDDDD...............................
                after all four VM entries            18 free · largest gap 18
FFFDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDPSSVVVVVVVVVV..................
 F  FM family    D  other data    P  patches    S  sine    V  VM    .  free
```

The [WASM workbench](web.cpp) runs the same C++ allocator and address fixups on the checked-in Arm bytes. For the digital sound checks, Unicorn executed the actual Thumb code from emulated internal SRAM. R35 used no physical devices, audio outputs, real SD or PSRAM.

## What fits

| Shared part | Arm bytes | Pages when separate |
|---|---:|---:|
| FM table with deltas | 1,024 | 1 |
| Envelope and accumulation | 72 | 1 |
| FM2, two operators | 176 | 1 |
| FM1, FM5 and FM32, six operators each | 468 + 504 + 664 | 3 |
| Four assembled programs | 48 | 1 |
| VM sine table | 2,048 | 2 |
| Loadable VM with scheduler, dispatcher and entry | 9,864 | 10 |

The first six components occupy 2,908 bytes. Packing them together costs three pages including 164 spare bytes. Separate allocation costs six pages for all four algorithms, or three for just one. The [R17 self-contained Glass](../r17/results/modules.csv) used two pages for a single sound. Choose grouping by what players recall together.

The first VM entry adds 13 pages to the packed family. Each following entry reuses the loaded interpreter, both tables, envelope and program page. Releasing the last VM entry frees those 13 pages. A separate 9,256-byte shared workspace stays resident in this experiment.

### How it plays

[The assembler](assemble.cpp) builds four programs. This one uses six operators with feedback.

```asm
.io 0 1
.group ops r0 fm6
sample:
  native fm1, x, ops
  write 0, x
  ret
```

[Native](fm.cpp) calls the same kernel 32 times inside one block entry. [The VM](interpreter.cpp) executes 96 instructions per block via the existing scheduler. Both use the same envelope and host-owned phase, increment, level and feedback words. The VM adapts the stock dispatcher to non-owning code and output spans. Only these four sample hooks were tested. The workspace serves one voice at a time.

[The packer](pack.py) checks named dependencies against ELF relocations. [The loader](pool.hpp) preflights a new set of entries in a small copy of the page layout. It copies each newly needed part once, patches 32-bit addresses with their Thumb bits, and binds callable entries. During compaction it walks in old address order and moves runs down with overlapping copies. It rebinds from the original fixups. Playback must be parked. Rendering uses direct pointers, with no page search, relocation or allocation.

## Did the sound change?

| Test | Result |
|---|---|
| R16 solo, 30 voices, 3,300 × 32 frames at 48 kHz | All 105,600 samples equal for both layouts. Rolling hash `f48792b7`. Moved at block 1,100 and unloaded unused entries at 2,200. |
| Four algorithms × two paths × two layouts | All 160 blocks matched before and after moves. Compared each wide sum, 21 words and envelope against the desktop native reference. |
| Held FM1 | 17 native blocks → 95 VM → 48 native. Moved 33 KiB, then 37 KiB including an overlapping move of the interpreter. All 5,120 samples and all states matched. |
| Invalid setups | Nine missing parts, nine damaged payloads, damaged directory, busy, full and fragmented states rejected. Previous bindings and pool bytes survived failed transactions. |
| Unified Studio desk | Six notes, CC74, release, three execution paths and three linked pool sizes. All nine renders matched 5,120 signed 32-bit sums each. |

[Checks](results/checks.csv) · [Page trace](results/layout.json) · [Linked sizes](results/parts.csv) · [Studio maps](results/unified.csv)

### What costs time

The [instruction trace](results/instructions.csv) counts Unicorn code hooks in the pool during the second 32-frame attack block. FM2 used 1,942 native versus 8,185 via the VM. FM1 used 5,014 versus 11,315. Each run also saw 279 host hooks. These counts describe the two paths. They cannot establish real clock cycles, deadlines or the duration of a move.

Earlier [R16 board measurements](../r16/README.md) support keeping hot code **and** program data in SRAM. Eight voices with both competing DMA reads peaked at 614 µs there. Leaving just the 12-byte program in flash reached 982 µs before stopping. That was a different build.

## Reproduce

From `labs/dsp-vm`, use the R17 toolchain, Arm GCC 12.2.1, the Pico SDK, CMake, Ninja, a host C++20 compiler and Python with [Unicorn 2.1.4](requirements.txt). The check builds the pinned R17 baseline when absent, then links disposable Studio copies. It never deploys to a board.

```sh
bash r35/check.sh
```

For the workbench, run `bash tools/web.sh` on a clean checkout. An existing complete web build only needs the following refresh and browser checks.

```sh
bash r35/web.sh
python3 tools/web_assets.py
node r35/browser.cjs http://localhost:8101/
node tests/demos.cjs http://localhost:8101/
```

The browser test compares the live page with seven recorded Arm layouts, then checks a full pool, independent removal, touch, keyboard and widths from 320 to 1,366 pixels. The Arm payload stays data in WASM.
