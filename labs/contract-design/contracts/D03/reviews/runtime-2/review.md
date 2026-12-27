# D03 runtime review · pass 2

**Approve** a0183f4760f68c2868654d610ea569b0ec0250c9. Both first reviews trace to fa174227ac7da36b70aa5e9357bc30284f1bcea3 with approved D01 and D02 inputs. Both material runtime findings are resolved. Entry retains one pointer and one result word without a runtime role selector or universal voice fields.

## Failure and lifetime

* **Coupled refusal.** The header now requires a proof against ordinary refusal after dependent mutation or private tentative work. A full required send refuses before A advances. Both schedules hold the three lanes through the join. Unexpected refusal by B after A advances faults the group, withholds publication and invokes D02 recovery without replay. Charge the longest executed prefix plus fallback. Preserving an earlier mix may require a separate 64-byte lane and commit.
* **Reuse.** The example reserves step zero for completion. At most three boundary checks reclaim finished slots after successful renders. Empty actions and quiet samples leave active tails occupied. Reset on onset distinguishes a cut from a continuing release. The FIFO retains stolen positions so a late Off cannot release a replacement. Reject the 256th outstanding same-key attack before mutation. These are private profile choices.
* **RR.** Meter success at 16 samples leaves a private result. Only reaching 32 publishes once. Closure can discard the partial result after the active call without another eligible turn. Bound service gaps for deadlines and pin through last read. A frozen copy solves retention alone.

## Inclusive work and storage

Source bounds for the note-only trio are 47 input visits, up to 141 candidate checks plus rank and identity updates, 94 transitions and stable scatter visits, 47 onset resets and 96 rendered frames including tails. Refresh empty slices too. Direct explicit calls remove the repeated symbol table. One batch dispatch still pays assignment, three active renders, surviving calls and result checks, binding writes and ordered mixing. Neither schedule needs synchronization between sequential renders.

Separately rounded Manager, tentative state, partition and slices total 1344 bytes. Include the 152-byte tentative copy and successful commit in time. Three private lanes and the shared wave add 192 and 512 bytes, bringing this subtotal to 2048 bytes before MIDI, mix destination, code, stack and scheduler resources. Pin explicit slices through last use. Account for nested scratch once at peak stack depth. Keep reachable MCU PB work and data in internal SRAM. Apply D01 ordering at asynchronous boundaries and budget descriptor service, IRQ, bus contention and deferred retirement without waiting in PB.

## Checks and limits

Unmodified v2 examples with both pinned final headers passed C++17 syntax and assertions with GCC 12.2, Clang 14 and Arm GNU 12.2.1 for Cortex-M0+ and M33 Thumb using -Wall -Wextra -Werror -fsyntax-only. Independent arithmetic verified the 1344-byte subtotal and byte cursor bounds for all 147440 nonnegative three-slice count combinations totaling at most 94. These checks do not execute the kernels.

V02 should compare actions and PCM across schedules on Linux/Pi, browser, RP2040 and RP2350 Arm/Hazard3. Include dense steals, repeated notes, late Off, active and completed tails, short storage, counter exhaustion, refusal before A, failure after A and deferred or cancelled RR. Require matching outcomes without replay, partial publication or premature reuse. Linked cost, SRAM fit and physical timing remain unqualified.
