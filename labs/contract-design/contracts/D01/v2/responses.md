# D01 · First review decisions

Both reviews request changes and identify root draft 9668f6966bf89be7f8bc916d41e0e541aa1c6490. See [draft evidence](../v1/analysis.md). All points accepted within existing architecture. Costs below are estimates.

## Planner · 95d225f3089b3d321f90c5fa358677583353cbf7

* **Smaller equivalent accepted.** One shared typed extent and geometry per region, derived history and mask. Seven required blocks cost eight allocations for mono. Zero public types, fields or required calls, one constexpr expression as before. F still determines which slot to reset.
* **P1 accepted.** Prove all strict span bounds offline before physical indexing. Include interpolation and independent heads, schedule even deliberate aliases. README and assertions show the five-block rejection. More SRAM only where retention actually requires it. Count limits and empty semantics must agree across bindings. D02 owns event format.
* **P2 accepted.** One ownership rule discharges constant facts offline. Check changing facts at handoff. Timed E06 keeps exact delivery checks. Untimed display and prefetch can pin one request without invented timestamps or repeated channel comparisons. Cancellation does not release storage.
* **P3 accepted.** Initialize padding and check the last representable window once at the owner. Examples cover t=0 and the first invalid F=3 window. No unsigned history subtraction or sample guard.

## Runtime · d338ebb6b1755c61fe03f01cda41b8f1cbf105cb

* **1 accepted.** Direct RX needs exclusive disposable storage and budgeted recovery. Success needs no payload copy. Failure requires retirement then empty restoration before access, or stop and re-prime. The example clears 64 bytes before history reads. Preserving prior edits instead costs 64 staging bytes and a successful 64-byte read plus write. No validity test on each tap.
* **2 accepted.** Publication freezes the coherent range through all acknowledgements. Include pending grants and the first conflicting alias or edit. Budget producer completion, dispatch, synchronization helpers, descriptor setup, barriers and cache work before first demand. Bound occupancy, IRQ delay, handler, deferred work and reverse visibility through first conflict. Charge bus interference separately. Reject unbounded strict paths. One service owner can aggregate all readers with one ready and return exchange per contiguous 2 KiB instead of 32 exchanges. A late retirement cannot authorize stale payload.
* **Local path accepted.** Borrow snapshot and pointers. Shared base and dynamic mask typically total eight bytes on 32-bit targets. One low-word add and mask plus addressing per run, separate moving heads only where needed. No R207 gate. Ordinary resets cost 96000 mono bytes/s at 48 kHz, zero on repeated ticks, 512 bytes on a full eight-block jump. Count-only reset for counted events. Budget SRAM clear helpers. Packing and frozen copies remain caller costs.

## Checks and remaining evidence

Host syntax and assertion command in README. Independent reset enumeration for N=1,2,4,8,16,32 across every F, starting residue and elapsed 0 through 2N compares entering labels with reset slots. This checks arithmetic only.

V01 should compare linked text, helper calls and stack including advancement against R207. Replay click, ordered edits, low-word wrap, full jump, delay rejection, stale delivery, pending TX at edit, failed RX history and late completion after timeout or cancellation on Linux/Pi, browser, RP2040 and RP2350 Arm/Hazard3. Expect identical visible samples or declared fault without premature reuse. No physical or timing qualification.
