# D01 runtime pass 2 — approve

No material issues remain. The refined header and example address both first reviews pinned by v2/handoff.json. Both trace to the same root draft c742d54533ab58a74031e717c9111e87f3d06916.

## Independent check

I ran the client before inspecting the v2 example. Changing future depth to three gives four history blocks using the same operations. At block 5, invalid −5 and +4 would alias +3 and −4. Both failed. The click crossed the physical wrap at block 8. Two fresh taps heard the history edit at 10 saturate. A simulated output retained block 8 through 12. Even disjoint input failed. Advance to 13 refused to clear that slot until retirement. After reuse for block 16, the stale ticket failed, input stayed hidden and failed retirement of the payload cleared sample 123. The current ticket itself was accepted.

From repository root, standard headers only, GCC 12.2.0 host and Arm GCC 12.2.1.

```sh
h=22be80891589fc5e580d9a12ace36142a9969502
c=labs/contract-design/contracts/D01
src=$c/reviews/runtime-2/client.cpp
t=$(mktemp -d)
git show "$h:$c/v2/contract.hpp" > "$t/contract.hpp"
c++ -std=c++17 -Wall -Wextra -Werror -I"$t" "$src" -o "$t/client" && "$t/client"
arm-none-eabi-g++ -mcpu=cortex-m33 -mthumb -Os -std=c++17 -Wall -Wextra -Werror -I"$t" -c "$src" -o "$t/client.o"
arm-none-eabi-nm -SC "$t/client.o"
arm-none-eabi-objdump -drC "$t/client.o"
git show "$h:$c/v2/examples.cpp" > "$t/examples.cpp"
(cd "$t" && c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo && ./demo)
```

Both host exits were zero. Observed client then example output follows.

```text
tap -26000 -26000
tap -32768 -32768
tap 0 0
rejected range=1 disjoint=1 reuse=1 stale=1
tap 0 0

click 12000 history -6000 -6000 range rejected 1
disjoint rejected 1 reuse blocked 1 recycled 0 stale rejected 1 input 9000
short input 600 -600 old tail 0
Tracks pinned 4000 flip 8000
Rhythm pinned 4000 flip 8000
```

## Refinement and admission

* Field grouping passes the M33 32-byte assertion, saving eight bytes against v1. Static geometry adds no state. Reserve 512 bytes of aligned PCM plus descriptor per lane before placement gaps, endpoint tickets and stack. Check DMA reach and bank contention offline.
* The example caches checked taps and uses header transitions. Finish views before submission or advance. M33 -Os read and edit bodies (22 and 18 bytes) each call locate (40 bytes). The compiler shared one read for my identical taps. Budget independent resolutions per port. Direct indexing needs no sample copies, locks or reader counts.
* Keep the typed recovery loop as proposed. The 154-byte advance body calls memset. Budget 512 bytes cleared at setup, 64 per ordinary rotation, up to eight clears totaling 512 per catch-up and another 64 per failed input. Bulk clearing adds a special case without demonstrated latency savings. Successful replacement pays padding at the source. The example verifies all 30 tail frames over populated history. No extra track scan or preclear.
* One owner and one outstanding transfer simplify admission. Require synchronized publication both ways and confirmed quiescence before completion, including cancellation. Drain duplicates before address reuse. Include bus, barriers, cache maintenance, FIFO, IRQ and owner service before the earliest conflicting access, next submission or recycle. Skip affected work on misses and reconcile later without waiting. Audit linked helpers and all playback code/data in internal SRAM across concurrent lanes. Object sizes establish neither residency nor response time.
* Tracks and Rhythm retain the old head during replacement. Keep long generations through last voice and transport use. Replay wrap and delayed retirement on RP2040/RP2350, Pi, desktop, mobile and WASM. V08 still needs missing flips, stale releases, sustained independent lanes and Tracks chords. Only host execution and M33 object inspection here. No hardware or concurrent timing qualification.
