# D03R runtime pass 1 — approve

No material runtime gap found. I followed the input handoffs from the draft through 30 earlier commits. The approved D03 and audit are evidence only. Keep the revision in a separate build.

## 1. Independent extension — pass

The isolated probe declares a last-frame observation job and a bounded service counter. I used the header before reading the draft's tests. The PB job rejected a null binding without changing 42, then returned −73 through the native entry. The RR job rejected zero turns, remained stopped, accepted one turn, reached idle and reset after stop and prepare. It needs no Ports or process stub. A separate three-slot index refreshed slot 2, rejected the sentinel and selected slot 1 as oldest. Finishing it compacted the remaining rank without moving provider state.

## 2. Remove the examples — pass

Only D03R, D02, D01 and standard headers were present in the isolated include tree. The signatures suffice for the two providers. The header handles lifecycle, entry selection, recovery primitives and optional ordering. Note identity, rendering and scheduling stay outside. The native caller must supply a constructed aligned job and compatible schema. Wrong non-null pointers have no dynamic protection.

## 3. Coverage — pass within scope

Mapping by inspection of v1/analysis.md and D03/audit/coverage.csv at 358866cc21ad0c46d3907133539fc1e47bf44939, with execution limited to the probe above.

* P01–07 event routing, generation, mixing, modulation, transport and recording compose ordered D02 windows and D01 views. Budget 51 events per input plus expansion and pending offs at each destination. Copy persistent history before borrowed views expire.
* P08–13 synth, kit and layered rack providers can share code and immutable tables with separate contexts. R229 and R249 need different ordering policies. Refresh age only for the chosen policy. A reused slot cannot identify a stale release. Tracks and Rhythm require consumer checks for retrigger, absent flip, choke and timed controls alongside independent Tracks chords. Preserve those V08 checks.
* P14–18 effects, conversion and metering use pinned history and direct source or sink bindings. My sink exercises the latter. Keep large delay storage external to reset assignments. P19–20 interpreter and mixed native ports require separately bounded execution and matching schemas. Lua resumption remains D09 work.
* P21–22 capture and CV need admitted staging or HAL delivery. P23–24 room and refill benefit from the tested service-only export. Device retirement, wire timing, storage latency and synchronization remain external. Other inventory owners can compose these entries without turning UI, tooling or callable libraries into mandatory PB jobs.

## 4. Planner uniformity — pass

Use Work to match rate, entry kind, dimensions and eligible turns, then validate actual schema, lifetime, capacity and inclusive cost before prepare. A has one PCM input and a scalar result binding. B has no block ports. A plan with no service grants cannot support B. Calling RR on A fails compilation below. The same rules handle both without a provider selector. Dimensions alone cannot prove pointer validity or execution time.

Serialize lifecycle, PB and RR on one owner. Discard exclusively owned failed PCM outputs (64 bytes each) or reset MIDI counts before delayed readers, or suppress all uses. Fault requires cleanup and fresh preparation. Budget IRQ interference, synchronized cross-owner publication and confirmed DMA retirement separately. No polling or blocking in these entries.

## 5. Unused cost — pass

Host jobs each occupied three bytes including empty members and active state. Adding the standalone Voices<3> costs eight bytes, absent from both jobs. M0+ GCC 12.2.1 -Os emitted edge_pb 54 bytes and countdown_rr 18 bytes, with no opposite entries. The latter calls a separate 28-byte Job::rr body. Voices::finish occupied 56 bytes. These are object bodies, excluding linked helpers. Native checks include null arguments, activity and PB range. The probe reads one sample or performs one bounded counter step. Neither path copies PCM nor scans a voice bank.

Rank is constant work. Vacancy, oldest and occupied replacement each scan at most N slots. Charge predicate work including any captured object copied by value. Prefer small reference captures. A pedal lift refreshing N occupants can cost N² visits. Include kernel work, reset temporaries, stack, helpers, pinned data and internal SRAM placement per build. Repeat native entry, recovery and slot checks across RP2040/RP2350, Pi, desktop, mobile and WASM. No physical timing or concurrent execution qualified.

## Reproduction

From repository root, GCC 12.2.0 host. Expected and observed exit zero with the line below. The final negative build must fail. It reported static assertion failed: no RR entry and a secondary missing step diagnostic.

```text
edge=-73 victim=1 sizes=3/3/8
```

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
src=$c/D03R/reviews/runtime-1/client.cpp
mkdir -p "$t/D01/final" "$t/D02/final" "$t/D03R/v1"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$c/D01/final/contract.hpp > "$t/D01/final/contract.hpp"
git show 29dfd601b3bfb0fe36403539b1da50f6165921b1:$c/D02/final/contract.hpp > "$t/D02/final/contract.hpp"
git show 6badfa06091eb0c5f6b173d34bfefb3ad7eed6c0:$c/D03R/v1/contract.hpp > "$t/D03R/v1/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$t/D03R/v1"
c++ $flags "$src" -o "$t/client" && "$t/client"
arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os -c "$src" -o "$t/p.o"
arm-none-eabi-nm -SC "$t/p.o"
arm-none-eabi-objdump -drC "$t/p.o"
! c++ $flags -DREJECT -c "$src" -o "$t/no.o"
```
