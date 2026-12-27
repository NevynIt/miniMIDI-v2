# D01 runtime review 1 — approve

The pinned v1 header supports the required musical path directly. No material gap found. Keep pre-mask rejection, explicit saturation, absolute time and the single outstanding external window. The example uses header transitions throughout. No predecessor dependencies.

## Reproduction

From the repository root with GCC 12.2.0, standard headers only. I ran the independent client before opening the example or evidence.

```sh
h=c742d54533ab58a74031e717c9111e87f3d06916
c=labs/contract-design/contracts/D01
t=$(mktemp -d)
git show "$h:$c/v1/contract.hpp" > "$t/contract.hpp"
src=$c/reviews/runtime-1/client.cpp
c++ -std=c++17 -Wall -Wextra -Werror -I"$t" "$src" -o "$t/client" && "$t/client"
git show "$h:$c/v1/examples.cpp" > "$t/examples.cpp"
(cd "$t" && c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo && ./demo)
arm-none-eabi-g++ -mcpu=cortex-m33 -mthumb -std=c++17 -Os -Wall -Wextra -Werror -I"$t" -c "$src" -o "$t/probe.o"
arm-none-eabi-nm -SC "$t/probe.o"
arm-none-eabi-objdump -drC "$t/probe.o"
```

Both host programs exited zero, in order.

```text
bounds=1 current=30000/30000
history=32767/32767
blocked=1 recycled=0 staleRejected=1 trackBytes=40
click 12000 history -6000 -6000 range rejected 1
reuse blocked 1 recycled 0 stale rejected 1 input 9000
Tracks pinned 4000 flip 8000
Rhythm pinned 4000 flip 8000
```

At block 7, −7 aliases +1 and +3 aliases −5. Both failed. The click crossed slot 7 to 0 at frame 31. Both readers resolved again after advance and heard the block 9 history mix clip. Borrow excluded edits through block 13. Advance to 14 failed without changing time or audio. After retirement, slot 0 returned empty for block 16. The duplicate ticket could not unlock the new input. Failed input discarded 99 and restored silence. The draft separately verifies successful publication.

## Runtime findings

* **Minor, descriptor layout.** Group now and serial before base and busy, then receiving. Estimated Arm layout with eight-byte Block alignment falls from 40 to 32 bytes per track by removing two padding gaps. Verify on target. Same planner geometry, fewer reserved SRAM bytes, unchanged operations. Retain owner and serial checks, drain callbacks before object reuse.
* **Minor, repeated resolution.** Cache each successful read once per port per job in the example, including the initial monitor and recorder checks. Arm GCC 12.2.1 emitted read, edit and locate bodies of 24, 18 and 40 bytes. Both wrappers push registers and call locate, which also saves registers. Rechecking both pointers by calling read again can cost four extra direct calls including locate if unoptimized across calls. No planner change. Keep bounds and busy checks at resolution. After that, 32 direct sample accesses need no dispatch, copies, leases or atomics. End local views before advance or submission.
* **Minor, recovery work.** In advance, consider a single contiguous whole-array clear for elapsed >= Slots if generated code improves for PCM. Preserve typed empty initialization for generic windows and reject busy reuse before clearing. The 154-byte advance body calls memset in its loop. For eight slots estimate up to eight helper calls reduced to one on full recovery, with identical 512 bytes written. Avoid adding a branch to normal work without measuring code size and latency. Prepare clears 512 bytes offline. Normal rotation writes 64 bytes per mono lane per block (96 kB/s at 48 kHz), failed receive another 64 per failure. Charge helpers, stack, SRAM placement and simultaneous lane recovery to the admitted workload. Object sizes exclude linked helpers and give no cycle guarantee.

## Scope and replay

R207's counted leases buy little for serialized local taps. Keep one owner and publish external work and retirement with synchronization in both directions. No waiting on a busy slot. Skip or silence the missed path and reconcile later. Include descriptor setup, barriers, cache work where required, bus contention, IRQ service and confirmed device quiescence through cancellation. An echoed ticket cannot identify a misattributed hardware interrupt. The pinned R275 peaks of 1509 synth cycles and 17262 setup-through-IRQ cycles illustrate differing scopes. Neither prices this API. R219 and R278 leave endpoint lead open. Use separate staged ranges for overlapping storage work (R269/R279), avoiding per-cell polling. R237/R280 remote endpoints need local storage and epoch checks.

For Tracks and Rhythm the example proves one retained head across a flip. Keep long sources immutable until the last voice and transfer retire, independent of musical cut. Preserve unrestricted polyphony. Replay the same wrap, fault and replacement checks on RP2040/RP2350 and Pi, desktop, mobile and browser targets, plus V08 missing flips and stale releases with independent lanes. Only host execution and M33 object inspection completed here. Physical timing, concurrent publication and full song replay remain unqualified.
