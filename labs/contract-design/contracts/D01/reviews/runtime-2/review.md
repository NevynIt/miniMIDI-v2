# D01 runtime review · pass 2

**Approve** refinement e28a92f0565c6e8da0e147ee8da7e889154853a6. Both first reviews trace to draft 9668f6966bf89be7f8bc916d41e0e541aa1c6490. The v2 header, examples and responses resolve both material runtime findings without adding public state or entry points.

## Ownership and response bounds

1. **Failed RX resolved.** The direct receive rule requires exclusive disposable storage. In the block 9 failure trace the dirty sample stays inaccessible while fallback plays elsewhere. Retirement permits recovery, and only the complete 64-byte clear permits the history tap to see zero. If still busy at the tap, fault and isolate. Preserving an earlier click requires staging and a validated commit (64 extra bytes and one block copy here). The successful direct path needs no payload copy or per-tap validity branch.
2. **Pending TX resolved.** Publication at t=6 freezes slot 1 even before submission. An immediate write through −5 conflicts. Without that write, the illustrated t=10 edit requires all acknowledgements four ticks before recycle. Decline, cancellation and timeout cannot silently unfreeze storage. A late completion can retire only its own grant. The timed 9/17 collision still requires full identity checks. Untimed single-request pinning avoids an artificial audio clock.

The two admission bounds are distinct. The nominal 2 ms to block 9 must cover production, dispatch, synchronization, setup, barriers and cache work with allowance for prefetch. Bound device occupancy, IRQ latency and service, deferred work and reverse visibility through first conflict, including coherent aliases. Account for bus interference. One service owner can aggregate a contiguous 2 KiB range into one ready/return exchange if all readers have retired before return. CPU/IRQ ordering and HAL completion are both required. Reject unbounded strict paths and report misses without waiting.

## Local work and placement

Source estimates only. One coherent snapshot per job, borrowed by callees. Prepared base and dynamic mask can share eight bytes on a 32-bit ABI. Each contiguous run needs at most one slot evaluation (low-word add and mask plus addressing). No compulsory indirection through a service, lease, atomic or sample copy. Independent heads, explicit mixing and packing remain caller work.

Proving spans before masking keeps retention checks offline. The −129 sample tap with F=3 requires sixteen mono blocks, doubling 512 bytes to 1024. Reject if rounded, aligned storage cannot fit the accessible bank. Keep the baseline MCU PB path including clear helpers in internal SRAM. One owner resets 64 bytes per ordinary mono advance, zero on repeat and up to 512 for the eight-slot jump. Budget that burst or fault and re-prime outside PB. Counted events need only logical emptying.

## Evidence and limits

Unmodified pinned examples passed GCC 12.2.0 with `c++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only examples.cpp`. Independent host arithmetic checked every F for powers of two N=1 through 32. The final window ends at frame 2⁶⁴−1 and the next future block starts at 2⁶⁴. For sample offsets from −32N through 32N−1, the requested block matched the window label of its physical slot exactly within the admitted bounds.

Carry click, ordered edits, wrap, jump, delay rejection, stale delivery, pending TX, failed RX and late cancellation replay to Linux/Pi, browser, RP2040 and RP2350 Arm/Hazard3. Expect identical samples or declared fault without early reuse. Linked helper cost, stack, bank contention, DMA coherence and physical deadlines remain unqualified.
