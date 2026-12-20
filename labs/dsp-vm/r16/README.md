# R16 · One FM sound, five ways to play it

**Keep the interpreter and active instructions in internal SRAM.** Use the VM for musical decisions. For this two-operator FM sound, a prelinked chain leaves room for other work at **24 voices**. Compiling a whole voice block buys similar headroom at **30 voices**.

[Measured limits](results/limits.csv) · [Memory placement](results/matrix.csv) · [R17 and R28 handoff](HANDOFF.md) · [Silent handback](results/handback.txt)

## How far does one M33 go?

One isolated RP2350 at 150 MHz, one core, 48 kHz, 32 frames every 666.67 µs. The register values, FM arithmetic, score, release tails and mixer match across paths at each voice count. All hot code and data are in SRAM for this table.

| Path | One voice, peak synth | Voices within budget | Peak whole job there | Voices using the lead | First count with a miss |
|---|---:|---:|---:|---:|---:|
| [VM arithmetic and table lookups](results/script.dsp) | 337 µs | 1 | 372 µs | 1 | 2 |
| [VM calling native fm2](pair.dsp) | 73 µs | 8 | 614 µs | 8 | 9 |
| Same assembly, resolved chain | 21 µs | 30 | 653 µs | 32 | 33 |
| Direct native call per sample | 17 µs | 36 | 655 µs | 39 | 40 |
| [Compiled C++ voice block](fused.cpp) | 16 µs | 39 | 662 µs | 43 | 44 |

“Within budget” means no job exceeded 666 whole microseconds. “Using the lead” allows a short delay as long as every block still reaches its output slot. Both boundaries and their failing neighbours were checked at least twice. These are tested limits for this 2.2-second phrase. Real transport, longer sessions and different patches can cost more.

At 43 compiled voices the buffer covered 76 and 78 long jobs in two runs. At 44 the ring filled. The direct path at 40 finished the score twice and computed the right samples, **but missed 396 deliveries each time**. This distinction matters to the player. A sample can be correct and arrive too late to play.

## The same patch in the VM and the chain

```asm
.io 0 1
.group pair r0 fm2
sample:
  native fm2, x, pair
  write 0, x
  ret
```

The interpreter dispatches three instructions per sample. For this straight-line private hook, the [existing resolver](../src/vm.cpp) binds the kernel and register base once. The [rack loop](../src/rack.cpp) can then run 32 samples at a time. Branches, shared writes and events inside the block can require general dispatch. The test extracts that loop and its accounting for a private voice. It does not time the rest of Rack's routing and scheduling.

The [fully scripted version](script.dsp.in) uses the same 256 base values and deltas as the kernel. The [host assembler](assemble.cpp) splits the packed table, inserts both declarations and runs the normal assembler. Two block selections plus return and 22 instructions per sample give 100 bytes of instructions. The program uses a 32-bit phase, signed Fixed16, 15-bit interpolation weights and rounding. A plain `sample` would have changed the waveform. The harness supplies the six operator registers and applies the same envelope outside the patch.

## Which bytes belong in SRAM?

The same eight voices play through the three-instruction VM program. Numbers are maximum measured job times in µs. Each column adds only the named competing reads. Overloads show the worst measured prefix up to the ring stop.

| Interpreter | 12-byte program | Idle | SRAM DMA | Flash DMA | Both |
|---|---|---:|---:|---:|---:|
| SRAM | SRAM | 614 | 615 | 614 | 614 |
| SRAM | Flash | 612 | 613 | 1,009 | 982 |
| Flash | SRAM | 625 | 626 | 2,334 | 2,459 |
| Flash | Flash | 630 | 631 | 2,619 | 2,485 |

All four placements completed in time with idle buses or SRAM traffic alone. With the competing flash stream, **only the all-SRAM placement completed**. The first pair of rows changes only instruction storage. Just 12 bytes fetched from flash were enough to cause an overrun. Across two repeats with both streams, that variant stopped after 625 and 629 jobs. Moving both hot paths back to SRAM restored all 3,300.

The link map places the same 6,020-byte dispatch body at `0x20000e80` and `0x10100080`. The two instruction arrays sit at `0x20016fb0` and `0x10100070`. [Full addresses](results/placement.csv) include the 100-byte script, shared FM table and staging buffers. Code selection moves the dispatch body only. Helpers, scheduling, literals, wave tables and mutable voice state stay in SRAM. Calls from flash to SRAM include the linker's branch stubs. The VM retains its original owned instruction vector for validation. Both timed paths fetch from the selected read-only span.

[DMA](traffic.hpp) repeatedly read 32 KiB windows of SRAM and the verified R33 flash image into separate discard words. Each read is 32 bits. Timer divisors of 128 and 512 request 4.6875 and 1.171875 MB/s respectively. Combined transfers were concurrent. The SRAM load approximates the payload of three 1,024-byte lanes per slot. The flash uses the ROM's conservative `03h` serial reads, QMI divider 12. This is a deliberately difficult case. Quad flash, other QMI settings, actual TDM, USB audio, SD and PSRAM traffic remain unmeasured.

The fragment check and VM binding can warm the cache. Hardware access and hit counters cover the whole take, including DMA. They cannot separate DMA and CPU misses. For the one-voice script on both flash paths with SRAM traffic, one take saw 72 misses and an 814 µs peak. Its repeat saw zero misses and 381 µs. Both met all publication targets. See the [complete matrix](results/matrix.csv).

## How to reproduce it

From `labs/dsp-vm` run either command offline. Both use a C++20 compiler and Python 3.11 or later. They never access devices or send audio to the host.

```sh
bash r16/check.sh
bash r16/check.sh --images
```

The second command also requires the [R33 toolchain](../r33/README.md), CMake, Ninja, GNU Arm 12.2.1 and `PICO_SDK_PATH`. It checks the exact RAM and scratch image digests, link map, symbols, and five size-only re-links. The linked ELF spans two memory spaces. Never load the entire ELF. [session.py](session.py) records the expired assignment. Use [R33 recovery](../r33/RECOVERY.md) only under a new assignment.

For the interactive chart run `python3 r16/view.py`, then `node ~/.agents/skills/visual-explainer/kit/render.mjs build-r16/Comparison.src.html` with that kit installed. Open `build-r16/Comparison.html` offline.

## Evidence and limits

- [124 retained hardware takes](results/bench.csv) include 88 on time, 4 completed with late publications and 32 controlled ring stops. The host compared 8,209,536 PCM16 samples directly with the unpacketized reference, including overload prefixes. All matched. An early six-voice take collided with an existing log filename. We kept the original, switched to microsecond timestamps and repeated the take. Only complete records enter the totals.
- [330,948 timing records](results/timing.bin.gz) capture work, start lag, synthesis and mix. The capture starts at frame 19,200 after silence. A rolling hash starts at frame zero. No audio files were retained. No physical output or microphones were used.
- The host compared 528 full renders across 1–48 voices, plus 88 runs under AddressSanitizer and UndefinedBehaviorSanitizer. Host address choices test correctness only. The physical board supplied the timing.
- The score, gate packing, mixer and envelope come from [R22](../spread/spread.hpp), revision `3213e96081f2`. R33 at `970a598ddd2c` supplied the direct reference, serial recovery and [slot timing](../r33/work.cpp). The M33 uses real compute time and a simulated transport clock. Slot k prepares k+3 with a three-frame copy guard. The overrun threshold is 4 ms of backlog. The [generator](prepare.py) leaves both inputs untouched. Between multiples of three, it uses the next full triplet score and renders only the requested prefix of voices.
- At **120 MHz and 18 voices**, R22's physical RP2040 with TDM peaked at 625 µs, R33's RP2350 at 422 µs and this direct RP2350 path at 418 µs. All three share rolling hash `13b1a11a` and the same capture digest. The R16 direct call sits behind the harness selector, which changes code generation. Its 4 µs difference from R33 cannot be attributed to an optimization. At 21 voices R22 missed 171 publications. R16 direct completed at 483 µs. No new RP2040 or distributed run was made.
