# D01 runtime review · pass 1

**Changes requested** on draft 9668f6966bf89be7f8bc916d41e0e541aa1c6490 (root handoff). Keep the single slot expression, zero public types and zero required runtime calls. Resolve the following two issues in the header rules and examples with no additional fields or entry points. Costs below are source estimates. Evidence references are to v1/analysis.md and its matrix.

## 1 · Material · Retirement alone cannot validate a direct receive

The asynchronous paragraph says to reject late deliveries before touching live storage and isolate until retired. README allows reserved direct RX. Consider E06 receiving block 9 into slot 1 on time at submission but completing after the playback cutoff. Silence elsewhere covers playback. At t=10 a P14 tap at −1 or a mixer adding to that cell can still consume rejected bytes after retirement. The owner normally clears it only at t=14. The same issue arises for a partial failed write. R237 late-copy rejection in the audio HAL row protects a staged copy. It does not demonstrate direct RX recovery.

Require direct RX into an exclusively reserved, disposable destination. Publish only a complete validated result. On failure keep it inaccessible through confirmed retirement, then restore the format's empty state before any access, or stop and re-prime the affected flow. If prior edits must survive rejection, stage and commit only after validation. Never clear a busy destination. Treat recovery as distinct from normal recycle.

The planner can use the existing access schedule to prove disposable contents and budget recovery or staging. Direct successful RX adds zero payload copies. Recovery costs one 64-byte clear for this mono example if resuming before recycle. Staging instead needs 64 extra bytes and a successful commit reads and writes 64 bytes each. No validity lookup per tap.

## 2 · Material · Bound the handoff through the first conflicting edit

For the README TX run and examples.cpp at_six, explicitly include the pending Core 1 grant in the freeze. At t=6 publication can precede DMA submission. An idle device during that gap proves nothing about outstanding readers. At t=10 the history replacement already conflicts, four blocks before recycle. Also slot(6,-5,7) conflicts immediately. Checking busy only at recycle misses both. The contention row's R275 outstanding IRQ case and R284 end costs support accounting for deferred service separately. Neither establishes this path's bound.

Move the analysis rule about first conflict and coherent granularity into the header. Freeze from publication until every granted reader retires, including declined submissions acknowledged without device access. A late completion can retire its own outstanding grant even when its payload is rejected. It cannot release a newer use. On missing retirement at any conflicting edit or reset, fault the affected flow without spinning. Preserve the independent slot 0 write only where coherence permits.

Use one prepared phase per contiguous range where possible. Prove constant channel and extent offline, validate changing identity and deadline once per grant. A single remote service owner can acquire ready once and release completion once after all its readers finish. The producer supplies the matching release and acquire. No per-cell counter or lock. For 2 KiB contiguous this is one exchange versus 32 cell exchanges. Split at wrap if necessary. Charge producer completion, dispatch, synchronization helpers, descriptor setup, barriers and required cache work before first device demand, then device occupancy, IRQ delay, handler, deferred work and reverse visibility through first conflict. Count bus contention separately from CPU work. Reject an unbounded strict dependency. The nominal 2 ms launch lead gives no retirement guarantee.

## Smaller local path · advisory

Keep R207's ordered behavior and discard its whole-track gate and atomic helpers. Pass the existing coherent job snapshot by reference to synchronous callees. Delete any implication that each call must reread the clock or resolve the arena. Use prepared pointers for tables, scratch and values. Share a base and mask across readers (8 bytes total on a conventional 32-bit ABI with dynamic mask), keeping only genuinely moving heads separately. No planner variant needed.

Hoist slot out of the 32-frame loop for contiguous PCM. Expect one low-word add and AND plus scaled addressing per run, potentially folded for constants. Split moving spans at block boundaries. No division helper, indirect accessor or sample copy required by D01. USB packing and frozen analysis beyond retention remain caller costs. Keep one owner reset per advancing track, zero on repeated ticks, count only for counted MIDI. Eight mono cells cost 512 bytes and ordinary reset traffic is 96,000 bytes/s per lane at 48 kHz. A full jump costs 512 bytes in one advance. Include any linked clear helper and its SRAM placement or take the stated off-PB fault path. V01 should compare linked text, helper calls and stack against R207, including advancement.

## Checks and replay

Pinned examples.cpp with unchanged sibling contract.hpp passed Debian GCC 12.2.0, c++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only. Independent host enumeration for N=1,2,4,8,16,32, every F and starting residue and k=0..2N matched physical slots of new minus old absolute window labels against the last min(k,N) resets. This checks arithmetic only.

Replay the click, ordered edits, low-word wrap and stale 9 versus 17 across RP2040, RP2350 Arm/Hazard3, Linux/Pi and browser simulation. Add pending TX at edit, failed RX followed by history read, and late retirement after timeout. Require identical visible samples or declared fault and no premature reuse. No target timing, coherence or physical transport qualification here.
