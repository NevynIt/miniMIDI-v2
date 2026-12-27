# D04R runtime pass 2 — approve

No material issue remains. I followed 43 predecessor commits from the refinement handoff. All three pass-one inputs pin 2de4a1619f9608d0a5c648e37e1a74a2692409ea. The header diff adds only the two lines documenting that including returns a new total and keeps no edge history. My assertions verify the original bound remains unchanged.

## 1. Independent extension — pass

The probe binds an unsigned reduction and a two-slot submission member. Two requests started FIFO. The second completed first and held capacity until collection. Pending preserved 88. After collection and slot reuse the old echo failed stale. Failure of the first preserved 11. The replacement produced 12. The probe calls the public transitions directly without a scheduler or adapter implementation.

## 2. Remove the examples — pass

The isolated build used only the pinned D04R header and standard library. The comments identify the serialized owner, distinct ticket storage, copied descriptors and external retirement. D01 and D03R remain integration references. No application types or previous approval files enter this build.

## 3. Coverage — pass within scope

Beyond the executed reduction and queue, these are inspection findings from the pinned draft analysis matrix and v2 responses.

* L01–02 routing and scalar controls use bounded direct calls. L03–04 actions and edits compose with peer revisions and score cutoffs. L05–08 use direct resident lookup or fixed conversion, staged ranges and maintenance for parsing, save and flush. R263/R264 require pinned generations and explicit retirement.
* P01–18 and P22 need actual event, voice, layer and frame multiplicities. P19–20 require closed imports. P21 and P23–24 can stage capture, network and refill requests. Surface and engine owners retain ordering and lifecycle. D05 owns device synchronization, D06 service grants and D10/D11 linked evidence validation.
* Tracks and Rhythm require distinct ready, absent, late and saturated outcomes. Pending at cutoff means silence and later drain without replay. Busy accepts nothing. Keep missing-flip cuts, choke, stale releases, timed controls and independent sustained chords in V08. The probe checks the underlying queue states only.

## 4. Planner uniformity — pass

The same fits rule admits one block unit at synthetic cost 2 + 2 × 4 = 10 and a service submission scanning two slots at 23. It rejects budget 9, three service units, profile mismatch, service from block and overflowing multiplicity. These are arithmetic fixtures. The compiler collapsed both source-level halvings into one shift. Check the linked implementation and charge that instruction sequence once when pricing an inlined body. A constexpr total cannot prove that the declared graph is complete.

One owner serializes all queue access. Reserve dispatch capacity first. Submit and start each inspect at most two slots here. Completion and collection are indexed. A successful round trip copies a two-byte request twice and a four-byte reply twice before transport. Bound response separately from queue residence, synchronized handoffs, worker service, IRQ, bus delays and publication. Never wait in PB. Confirm quiescence before failure publication and separately retire D01 reservations. Drain before address reuse or serial exhaustion.

## 5. Unused cost — pass

Arm GCC 12.2.1 Cortex-M0+ -Os objects exclude main and printing in both builds.

| Configuration | size text | data | BSS | half / quarter symbol bytes |
|---|---:|---:|---:|---:|
| Direct with constexpr checks | 24 | 0 | 0 | 4 / 4 |
| Add pool and submission | 96 | 0 | 28 | 4 / 4 |

Each direct body is a shift and return. No live bound storage, division or dispatch appeared. The enabled sendItem body occupies 64 bytes. The text column includes object metadata. Only submission is enabled for this comparison. Add tickets, completion code, stack, helpers and transport separately. Keep planning arithmetic offline and verify internal SRAM placement and interference for each linked target. Repeat pressure and recovery on PC/WASM, Pi, mobile and RP2040/RP2350. No hardware timing or concurrency qualification.

## Local reproduction

GCC 12.2.0 host from repository root. Expected and observed exit zero with

```text
budget=10 recovered=12 pool=28 ticket=16
```

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
src=$c/D04R/reviews/runtime-2/client.cpp
git show b6a557dbca673a74bfefd6e4785848857bb40afa:$c/D04R/v2/contract.hpp > "$t/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$t"
c++ $flags -DENABLE "$src" -o "$t/client" && "$t/client"
for mode in direct enabled; do
  opt=
  if [ "$mode" = enabled ]; then opt=-DENABLE; fi
  arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os -DOBJECT $opt -c "$src" -o "$t/$mode.o"
  arm-none-eabi-size "$t/$mode.o"
  arm-none-eabi-nm -SC "$t/$mode.o"
done
arm-none-eabi-objdump -dC "$t/direct.o"
```
