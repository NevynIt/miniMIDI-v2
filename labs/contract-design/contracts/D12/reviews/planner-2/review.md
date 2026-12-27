# D12 planner review 2

**Approve.** All three first-pass handoffs trace to 4cdc1ff557683dd81ec6d9d13ed9358a1cf18b58. The refined header compares byte for byte equal. The guide closes the cross-lane identity gap without a new packet field, runtime registry or application variant.

## 1. Independent extension

The [probe](client.cpp) starts node 3 at frame 320 and fans one 12-byte record out to subscribers with different arrival windows. Channel 8 was rejected as stale at the channel 7 receiver. The four-cell receiver admitted source 10 immediately and refused a duplicate. The two-cell receiver returned early. Retaining the packet until closing priming gap 10 allowed one retry. Both delivered 23 at effective block 12. After isolation and reselection in the same epoch and plan, a saved packet stamped with the new start block 20 still failed stale because its generation had retired.

## 2. Remove the examples

Isolated header and client passed with GCC 12.2 on x86-64. Only D01 enters compilation. From repository root with this review checked out run

```sh
set -e
t=$(mktemp -d)
p=labs/contract-design/contracts
mkdir -p "$t/D01/final" "$t/D12/v2"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$p/D01/final/contract.hpp >"$t/D01/final/contract.hpp"
git show 70b75eeac448d32d28d97efc2cfab1c1996a0823:$p/D12/v2/contract.hpp >"$t/D12/v2/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -O2 -I$t"
echo '#include "D12/v2/contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
for mode in '' -fsanitize=undefined; do
  c++ $flags $mode "$p/D12/reviews/planner-2/client.cpp" -o "$t/test"
  UBSAN_OPTIONS=halt_on_error=1 "$t/test"
done
```

Expected and observed per mode, exit zero

```text
packet=56 receivers=104/80 value=23
```

## 3. Coverage

Executed controller bookkeeping, local fan-out and generation rejection. By inspection, M85–87 must combine D11 node and route validation, D10 group retirement, D05 transfer quiescence and D06 worst-case service. Withdraw cached grants externally. Keep SWD cold bootstrap separate from R280 resident maintenance. Verify physical high impedance before reassigning a lane. No physical demultiplexing, wiring, timing or maintenance concurrency was tested.

Keep D01 history for unchanged listeners and D02 equal-offset order. Tracks sustained chords need source-specific recovery. Rhythm flips and choke need pinned assets and complete versions through frame 31→0. D11 adapters retain opaque data and obtain consent before restricted export. V08 still needs compensated playback comparison.

## 4. Planner uniformity

The guide now groups every selectable path at each common decoder by ticket and channel across lanes and directions. Reject different sources or divergent fan-out copies. Lane-local reuse requires retained and verified physical provenance or translation before merging. Bind the map to the plan and match writer to node. The probe checks same-lane duplicate channel refusal and distinct logical delivery. Cross-lane validation belongs to offline preparation and the adapter. The per-lane mask alone cannot prove it.

For either subscriber, immediate admission requires target minus cursor strictly below depth. With lead two and arrival at source cut, choose four cells or prove independent retention and timely retry. Reject a two-cell plan lacking that guarantee. Budget latest arrival, framing, guards and deployment traffic separately. Maintain serialized ownership until retirement.

## 5. Unused cost

The four-cell receiver costs 104 host bytes versus 80 for two. A dedicated retained packet costs 56 more, making the smaller option 136 bytes before retry bookkeeping. Use four here unless a pinned packet already exists and retry service fits. Each successful subscriber copies 12 bytes in and 12 out. Charge rejected attempts and gap clearing too. The diagnostic wire representation takes 48 bytes before protection. Omitted streams need no endpoint allocation or polling. Host layout establishes no device cycle bound.
