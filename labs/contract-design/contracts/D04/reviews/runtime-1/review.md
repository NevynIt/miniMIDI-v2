# D04 runtime review 1 — approve

No material API gap found. Keep direct scalar calls, a prepared route index and a serialized descriptor pool. The example uses header operations for delivery and processing. The following refinements are optional.

## Costs and suggested edits

* **Minor, dry path.** The README charges pack on both blocks. The example calls it once on block 1 (line 94). Label two packs as the conservative budget for two transmitted blocks. Actual conversion reads 64 bytes and writes 96 in 32 iterations once per profile. Resolve boundary once before readers. When the wet output has no other consumer, skip the stateless Gain on dry blocks. This saves one PB call, a trim read, 32 scales and 64 output bytes. Keep the wet maximum for admission. Do not extend this shortcut to effects with tails. R224 supports ordered value application, R230 the fixed packing convention.
* **Minor, descriptor layout.** For Loads the current Slot places a byte before Clip and another after sequence. With ordinary Arm alignment, grouping sequence and Clip ahead of input and phase should reduce each slot from 20 to 16 bytes, the two-slot pool from 44 to 36. Host estimate 72 to 56 for the pool. Recheck other record types before adopting. No public format, extra branch or planner variant required. Budget live ticket copies separately. At two outstanding loads, two submit tickets and two worker echoes add 48 bytes on the draft Arm ABI.
* **Minor, hit copies.** atHit clears out, polls into a temporary Clip and copies a successful descriptor to out. Consider polling directly into out and clearing on non-ok or malformed results. Preserve late translation, absent semantics and consumption of invalid terminal replies. This removes one source-level Clip assignment and a temporary on success. Measure generated code before changing it. No payload movement or planner change.

Arm GCC 12.2.1 Cortex-M0+ -Os emitted submit 60, start 64, finish 50, poll 62 and atHit 96 bytes in my object, excluding callees. These are code sizes. The client calls submit four times and start three times, at most 14 slot inspections total. Finish and poll use indexed checks. Each successful submission and dispatch copies one request each way through the pool. Each successful finish and consumption copies one reply each way. Larger records or N require new inclusive bounds. Keep FIFO scans for small pools. Avoid allocating an index queue without measured need. Serial exhaustion requires planned drain and fresh identity. At one acceptance per 48 kHz block the 32-bit serial lasts about 33 days, an estimate independent of pool size.

Charge D03 preparation separately at the plan cutoff. My playback block uses two ordered hits, 32 one-lane sampler visits, two source samples, 32 in-place fixed scales and one pack. No polling, indirect service dispatch or locks per frame. Bind any optional native import once. Include linked helpers, stack, active clips, code and scratch in internal SRAM admission. Count scheduler and interrupt interference inside the shared 666.67 µs block budget.

R215 and R264 support distinct publication and retirement. Reserve downstream space before start. Budget synchronized handoffs in both directions, DMA visibility, bus delays, IRQ and return service. No worker may mutate the owner pool. A quick refusal or acceptance bounds caller work only. Include queue residence, worker completion and owner service before the musical cutoff. On cancellation confirm quiescence before fail, then consume. Retain the kit generation through last playback and transfer use. R263 catalog resolution and storage maintenance stay outside playback.

## Independent execution

Before reading the draft demo or research I filled two slots, observed busy, dispatched FIFO and completed the second first. The first missed cutoff and cleared a previously populated clip. Reusing the consumed second slot rejected its old completion. Draining the first later left the frozen choice silent. A separate empty reply returned absent. The D03 sampler sounded only the ready hit at frame 9. Invalid trim preserved half gain and −6000 packed as bytes 00 90 e8.

From repository root, GCC 12.2.0 host and standard headers. D04 pins D03 and D01. D03's reviewed revision 920eb177d50a33d562777ef9ecd171c3bf7ea913 traces through both first reviews to draft 0b3c2bcbce21f22eaf976d13cffb15686d3ae8d3 for the D02 include.

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
h=485e0c0fcf4e5dc0ccc188689c5f4d724c990eac
src=$c/D04/reviews/runtime-1/client.cpp
for pair in D03:0620a6f305562ab0af654d2689dea2aded1c5a2c D01:1849d20afadfa6b5a44754b4488567036c44d024 D02:29dfd601b3bfb0fe36403539b1da50f6165921b1; do
  d=${pair%:*}/final
  mkdir -p "$t/$d"
  git show "${pair#*:}:$c/$d/contract.hpp" > "$t/$d/contract.hpp"
done
mkdir -p "$t/D04/v1"
git show "$h:$c/D04/v1/contract.hpp" > "$t/D04/v1/contract.hpp"
c++ -std=c++17 -Wall -Wextra -Werror -I"$t/D04/v1" "$src" -o "$t/client" && "$t/client"
arm-none-eabi-g++ -mcpu=cortex-m0plus -mthumb -Os -std=c++17 -I"$t/D04/v1" -c "$src" -o "$t/p.o"
arm-none-eabi-nm -SC "$t/p.o"
git show "$h:$c/D04/v1/examples.cpp" > "$t/D04/v1/examples.cpp"
(cd "$t/D04/v1" && c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo && ./demo)
```

Both exits were zero. Client then demo printed

```text
late=1 absent=1 pool=72 ticket=16
hits=0/-6000/3000 packed=0090e8
Tracks dry 16384 wet 8192 off -4096 absent 0 late 0 busy 1
Rhythm dry 16384 wet 8192 off -4096 absent 0 late 0 busy 1
queue 72 ticket 16 clip 16 packed 96
```

Replay pressure, out-of-order completion, cutoff and stale tickets on RP2040/RP2350, Pi, desktop, mobile and WASM. Preserve Tracks and Rhythm distinctions between saturation, deliberate absence and late delivery through V08 repeated flips and independent sustained voices. Host execution and object inspection only. No physical timing or concurrent transport qualification.
