# D01 · Shared memory and circular buffers — first draft

[Header](contract.hpp) · [Examples](examples.cpp) · [Evidence and coverage](analysis.md)

One prepared typed array serves all readers. Only clocked tracks need an index operation. There are no predecessor contracts or proposed architectural changes.

```text
Core 0, t=6       past             now      future
absolute          2   3   4   5     6      7   8   9
physical          2   3   4   5     6      7   0   1
                  └─ becomes 10 at t=7             ↑ click
```

## Two readers, one writable history

At 48 kHz one block lasts 666⅔ µs. Reserve 512 bytes for eight mono blocks. At block 6 write +12000 to sample zero of block 9 (frame 288). A deliberate tap at −5 also hits slot 1. This alias grants no authority to deliver a packet for an expired interval.

| Current block | Owner empties before jobs | Core 0 in execution order |
|---|---|---|
| 7 | 2 for block 10 | click untouched |
| 8 | 3 for 11 | current wraps from 7 to 0 |
| 9 | 4 for 12 | USB reader A packs +12000 and advances |
| 10 | 5 for 13 | writer replaces sample at −1 with −6000, delay reader B reads −6000, explicit addition of 500 leaves −5500 |
| 11–13 | 6, 7, 0 respectively | block 9 remains addressable |
| 14 | 1 for 17 | all 32 samples cleared |

A packed value survives the edit. A retained read-only pointer would see the edit if still valid. Each head may move in samples. From block 8 sample 0, stepping back one lands at block 7 sample 31. Writers use identical addressing. For saturation mix wide and clamp before narrowing. A jump from 6 to 14 resets all eight cells once. With F=0 the new far edge is current.

## Same click, independent transport run

Core 0 publishes the complete 64 bytes for block 9 at block 6. Core 1 acquires the ready indication, checks identity and hands the range to TX DMA. Three blocks give a nominal 2 ms start-to-start interval. Subtract producer work, service jitter and FIFO prefetch before admitting that lead. No edit of slot 1 while DMA reads it. Slot 0 can still change if independently coherent. After confirmed completion Core 1 releases the range back and Core 0 acquires completion before editing. A history edit then changes what B reads even if the device has yet to emit the buffered sample.

If still busy at reuse, fault the lane and quarantine the range. Never clear underneath DMA. A late block 9 when expecting 17 collides at slot 1. Drop it before writing. Receive into staging when identity cannot be checked before transfer. A direct RX destination requires exclusive reservation through validation and completion. Silence or another declared fallback must come from safe storage. A matching clock alone guarantees neither readiness nor delivery.

## Other bindings and limits

A prepared 100-element PCM16 table takes four allocation units (256 bytes), still only 100 readable elements. A scalar may share a suitably aligned parameter bank. Scratch can be reused after the last scheduled caller returns. A MIDI window can use multiple units with count reset on recycle. No format or queue policy here. A 2 KiB transfer spans 32 units, one ownership handoff per contiguous range, with split or staging at wrap.

Same source rules for RP2040, RP2350 Arm or Hazard3, Linux/Pi and browser simulation. Bind locally for each ABI. Replay identical frame, channel, edit order, miss and reset vectors on virtual and physical adapters before release. DMA coherence, bank costs, lead and worst-case timing remain open. No implementation, release build or provider qualification.

Host check passed with Debian GCC 12.2.0 using
`c++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only examples.cpp`.
Assertions cover mono extent, signed aliases, low-word wrap, ordered edits and stale identity. The illustrative HAL declaration is unlinked. No target layout dependency beyond PCM width.

Independent host arithmetic check matched all eight values in each R207 golden.csv row (6–15), starting with 100 through 107, replacing slot 1 at 6 and 10 and clearing (t+3) modulo 8 on advances. The extra addition in examples.cpp is a separate extension. Catalogue check found 57 rows and exactly one occurrence of each M01–M90 in the coverage column.
