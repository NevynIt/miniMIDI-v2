# D04R runtime pass 1 — approve

No material runtime gap found. I followed the draft handoffs through 39 predecessor commits. D03R and D01 are integration references. The only build input beyond the standard headers is D04R v1. Keep earlier D03/D04 builds separate.

## 1. Independent extension — pass

Before reading the draft probes I bound two byte extractions to a direct sum and a separate service submission to a one-slot pool. The custom request uses a default member initializer. Direct execution returned 5. Pending and failed collection preserved 77. An unread failure held capacity until collection. After reuse an old completion was rejected, the new reply returned 12 and a second collection failed stale. This exercises the real admission and state transitions with no worker framework.

## 2. Remove the examples — pass

The isolated build included only contract.hpp, cstdint, type_traits and cstdio. The header makes the distinction between declaring evidence and calling the function clear. No job registration, DSP, device adapter or application status mapping is required. The draft folder has no publication page. Local verification covers the review files and executable probe.

## 3. Coverage — pass within scope

By inspection of the pinned v1 analysis matrix and README, beyond the executed paths above

* L01–02 route selection and scalar values fit direct calls. L03–04 peer actions and score edits compose with owner revisions and cutoff rules. Local tickets cannot deduplicate peers.
* L05–08 resident lookups and fixed conversion can run directly. Stage range operations, flush and save through small descriptors. Keep identity resolution, allocation and parsing outside playback. R263/R264 require pinned generations and separate retirement.
* P01–18 and P22 can multiply direct costs by actual events, operators, layers or frames. P19–20 require closed imports and bounded interpretation. P21 and P23–24 need staged capture, network or refill service. D05 owns actual device completion. Surface, engine and tooling owners retain UI, synchronization, scheduling and linked evidence checks.
* Tracks and Rhythm need separate ready, declared absent, late and saturated decisions. Pending at cutoff means cut and drain later. Busy creates no obligation. Keep policy with the consumer, including no replay, independent Tracks chords, stale releases, choke and automation. Repeat in V08. These musical paths were inspected only.

## 4. Planner uniformity — pass

One fits rule checks profile, caller path, units and available cycles for a free function and a queue member. Synthetic exclusive 5 plus two calls at 3 gives 11. Compile-time checks accepted 11 and rejected 10, oversized units, multiplication overflow, profile mismatch and a service-only child under a block caller. These numbers test arithmetic only. The planner must verify all reachable edges, multiplicities and actual linked code including helpers. Reject missing bounds. Do not double-charge an inlined leaf already included in measured parent work.

One owner serializes the queue. Reserve downstream capacity first. Submit and start each inspect at most N slots. Finish, fail and poll use indexed checks. Admission bounds response time only. Budget queue residence, synchronized handoffs, bus and IRQ delays, worker service and owner return separately. Never spin in PB. Confirm quiescence even on failure, invalidate partial payloads and retire D01 transfers independently. Drain before address reuse or serial exhaustion.

## 5. Unused cost — pass

Arm GCC 12.2.1 Cortex-M0+ -Os results in bytes

| Object | text | data | BSS | low | pairLow |
|---|---:|---:|---:|---:|---:|
| Direct only | 30 | 0 | 0 | 4 | 10 |
| Full probe | 701 | 0 | 20 | 4 | 10 |

The direct object contains only the two function symbols. The sum uses five instructions including return, with inlined masks and no dispatch or admission check. The full object includes main, assertions and printing references. Its total delta cannot price the queue alone. Submit, start and poll bodies occupy 48, 40 and 56 bytes respectively. Budget live tickets separately. A successful round trip copies the four-byte request twice and two-byte reply twice before external handoffs. Queue initialization belongs in setup. Keep constexpr evidence offline to avoid runtime division in including. Verify linked helpers, stack, SRAM residency and interference per target. Repeat pressure and recovery on desktop, WASM, Pi, mobile and RP2040/RP2350. No hardware timing or concurrency qualification.

## Reproduction

From repository root, GCC 12.2.0 host. Expected and observed exit zero with

```text
sum=5 budget=11 reply=12 pool=20 ticket=16
```

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
src=$c/D04R/reviews/runtime-1/client.cpp
git show 2de4a1619f9608d0a5c648e37e1a74a2692409ea:$c/D04R/v1/contract.hpp > "$t/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$t"
c++ $flags "$src" -o "$t/client" && "$t/client"
for mode in direct full; do
  opt=
  if [ "$mode" = direct ]; then opt=-DDIRECT_ONLY; fi
  arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os $opt -c "$src" -o "$t/$mode.o"
  arm-none-eabi-size "$t/$mode.o"
  arm-none-eabi-nm -SC "$t/$mode.o"
done
arm-none-eabi-objdump -dC "$t/direct.o"
```
